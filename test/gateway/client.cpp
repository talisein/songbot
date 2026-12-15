// Minimal D++ bot for the gateway fixture: logs everything D++ says, with
// timestamps, plus one STATE line a second describing shard 0's heartbeat
// bookkeeping, from a cluster timer (the event loop's own thread).
//
//   client SECONDS
//
// Exits after SECONDS via cluster::shutdown(), so ASan/UBSan get a normal
// teardown to report on.
//
// REST_PER_SEC=N in the environment also issues N plain HTTPS requests a
// second, each a full open, read and close on a request-queue thread while the
// gateway runs on the event loop's. A REST line a second counts them, and a
// final one after a drain says how many never completed.

#include <dpp/dpp.h>

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

namespace {

std::string fd_target(const std::string& fd) {
	std::error_code ec;
	auto t = std::filesystem::read_symlink("/proc/self/fd/" + fd, ec);
	return ec ? std::string("<closed>") : t.string();
}

// socket inode -> "remotehexaddr:port/state" for every TCP socket in this
// network namespace, from /proc/self/net/tcp{,6}.
std::map<std::string, std::string> tcp_by_inode() {
	static const char* states[] = {"?", "ESTABLISHED", "SYN_SENT", "SYN_RECV", "FIN_WAIT1", "FIN_WAIT2",
				       "TIME_WAIT", "CLOSE", "CLOSE_WAIT", "LAST_ACK", "LISTEN", "CLOSING"};
	std::map<std::string, std::string> m;
	for (const char* f : {"/proc/self/net/tcp", "/proc/self/net/tcp6"}) {
		std::ifstream in(f);
		std::string line;
		std::getline(in, line);
		while (std::getline(in, line)) {
			std::istringstream ss(line);
			std::string sl, local, remote, st, txrx, trtm, retr, uid, timeout, inode;
			ss >> sl >> local >> remote >> st >> txrx >> trtm >> retr >> uid >> timeout >> inode;
			const unsigned s = std::stoul(st, nullptr, 16);
			const unsigned port = std::stoul(remote.substr(remote.find(':') + 1), nullptr, 16);
			m[inode] = "remote_port=" + std::to_string(port) + "/" + (s < 12 ? states[s] : "?");
		}
	}
	return m;
}

// The engine's own registration map (socket_engine_base::fds), which is
// protected. A derived class may form pointers to protected members, and a
// member pointer can then be applied to any socket_engine_base; peek is never
// instantiated. stats.active_fds is not used: register_socket replacing an
// existing entry counts an update, not an active fd, so it drifts.
struct peek : dpp::socket_engine_base {
	static constexpr auto fds_ptr = &peek::fds;
	static constexpr auto mutex_ptr = &peek::fds_mutex;
};

std::string engine_view(dpp::socket_engine_base& e) {
	std::shared_lock lock(e.*peek::mutex_ptr);
	const auto& fds = e.*peek::fds_ptr;
	std::string out = "registered=" + std::to_string(fds.size()) + " {";
	bool first = true;
	for (const auto& [fd, ev] : fds) {
		std::string flags;
		flags += (ev->flags & dpp::WANT_READ) ? "R" : "";
		flags += (ev->flags & dpp::WANT_WRITE) ? "W" : "";
		flags += (ev->flags & dpp::WANT_ERROR) ? "E" : "";
		flags += (ev->flags & dpp::WANT_DELETION) ? "D" : "";
		out += (first ? "" : ", ") + std::to_string(fd) + ":" + (flags.empty() ? "-" : flags);
		first = false;
	}
	return out + "}";
}

// What the kernel says the socket engine can still hear about: every fd each
// epoll instance in this process watches (fdinfo "tfd:" lines), and what each
// one is. An fd that is not listed here can never produce an epoll event.
std::string kernel_view() {
	const auto tcp = tcp_by_inode();
	std::string out;
	for (const auto& e : std::filesystem::directory_iterator("/proc/self/fd")) {
		const std::string fd = e.path().filename().string();
		if (fd_target(fd) != "anon_inode:[eventpoll]") {
			continue;
		}
		std::ifstream info("/proc/self/fdinfo/" + fd);
		std::string line;
		out += "epoll_fd=" + fd + " watches={";
		bool first = true;
		while (std::getline(info, line)) {
			if (line.rfind("tfd:", 0) != 0) {
				continue;
			}
			std::istringstream ss(line.substr(4));
			std::string tfd;
			ss >> tfd;
			std::string what = fd_target(tfd);
			if (what.rfind("socket:[", 0) == 0) {
				const std::string ino = what.substr(8, what.size() - 9);
				auto i = tcp.find(ino);
				what = "tcp " + (i == tcp.end() ? std::string("not-in-proc-net-tcp") : i->second);
			}
			out += (first ? "" : ", ") + tfd + ":" + what;
			first = false;
		}
		out += "} ";
	}
	return out;
}

struct rest_counts {
	std::atomic<uint64_t> issued{0};
	std::atomic<uint64_t> completed{0};
	std::atomic<uint64_t> timed_out{0};
	std::atomic<uint64_t> errors{0};

	/* Held by a timer tick while it issues, and taken to set stopping: once the
	 * main thread has set it, no tick is issuing and none will, so issued is final */
	std::mutex issue_mutex;
	bool stopping{false};

	/* completed is bumped under done_mutex and done_cv notified, for the drain */
	std::mutex done_mutex;
	std::condition_variable done_cv;

	void complete_one() {
		{
			std::lock_guard lock(done_mutex);
			completed++;
		}
		done_cv.notify_all();
	}

	uint64_t outstanding() const {
		return issued.load() - completed.load();
	}
};

std::string stamp() {
	using namespace std::chrono;
	const auto now = system_clock::now();
	const std::time_t t = system_clock::to_time_t(now);
	const auto ms = duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000;
	char buf[32];
	std::strftime(buf, sizeof buf, "%H:%M:%S", std::localtime(&t));
	char out[48];
	std::snprintf(out, sizeof out, "%s.%03lld", buf, static_cast<long long>(ms));
	return out;
}

}

int main(int argc, char** argv) {
	const int seconds = argc > 1 ? std::atoi(argv[1]) : 60;

	/* Before bot: REST callbacks can still run while the cluster is torn down */
	rest_counts rest;
	dpp::cluster bot("fixture-token", 0, 0, 0, 1, false);

	bot.on_log([](const dpp::log_t& e) {
		std::printf("%s CLIENT %-8s %s\n", stamp().c_str(), dpp::utility::loglevel(e.severity).c_str(), e.message.c_str());
		std::fflush(stdout);
	});

	bot.on_ready([](const dpp::ready_t& e) {
		std::printf("%s CLIENT on_ready session=%s\n", stamp().c_str(), e.session_id.c_str());
		std::fflush(stdout);
	});

	bot.start_timer([&bot](dpp::timer) {
		dpp::discord_client* s = bot.get_shard(0);
		if (s == nullptr) {
			std::printf("%s STATE  no shard 0\n", stamp().c_str());
		} else {
			std::printf("%s STATE  shard=%p connected=%d interval_ms=%u ack_age_s=%lld hb_age_s=%lld\n",
				    stamp().c_str(), static_cast<void*>(s), s->is_connected() ? 1 : 0, s->heartbeat_interval,
				    static_cast<long long>(std::time(nullptr) - s->last_heartbeat_ack),
				    static_cast<long long>(std::time(nullptr) - s->last_heartbeat));
			std::string diag;
			for (const auto& [name, value] : s->connection_diagnostics()) {
				diag += " " + name + "=" + std::to_string(value);
			}
			std::printf("%s DIAG  %s\n", stamp().c_str(), diag.c_str());
		}
		const dpp::socket_stats& st = bot.socketengine->get_stats();
		std::printf("%s ENGINE active_fds=%llu reads=%llu writes=%llu errors=%llu deletions=%llu updates=%llu\n",
			    stamp().c_str(), static_cast<unsigned long long>(st.active_fds),
			    static_cast<unsigned long long>(st.reads), static_cast<unsigned long long>(st.writes),
			    static_cast<unsigned long long>(st.errors), static_cast<unsigned long long>(st.deletions),
			    static_cast<unsigned long long>(st.updates));
		std::printf("%s KERNEL %s\n", stamp().c_str(), kernel_view().c_str());
		std::fflush(stdout);
	}, 1);

	// Side by side, once a second: the fds the engine still holds a
	// registration for, and the fds the kernel's epoll interest list holds.
	// A dead socket shows as present in FDS and absent from KERNEL.
	bot.start_timer([&bot](dpp::timer) {
		std::printf("%s FDS    engine %s | kernel %s\n", stamp().c_str(),
			    engine_view(*bot.socketengine).c_str(), kernel_view().c_str());
		std::fflush(stdout);
	}, 1);

	const char* rest_env = std::getenv("REST_PER_SEC");
	const int rest_per_sec = rest_env ? std::atoi(rest_env) : 0;
	/* Short, so a request the engine lost shows as an error within the run */
	constexpr uint16_t rest_timeout_s = 5;
	if (rest_per_sec > 0) {
		bot.set_request_timeout(rest_timeout_s);
		bot.start_timer([&bot, &rest, rest_per_sec](dpp::timer) {
			std::lock_guard issuing(rest.issue_mutex);
			if (rest.stopping) {
				return;
			}
			for (int i = 0; i < rest_per_sec; ++i) {
				const uint64_t n = rest.issued++;
				bot.request("https://discord.com/fixture/rest/" + std::to_string(n), dpp::m_get,
					    [&rest, n](const dpp::http_request_completion_t& r) {
					if (r.error == dpp::h_connection) {
						rest.timed_out++;
					} else if (r.error != dpp::h_success) {
						rest.errors++;
					}
					if (r.error != dpp::h_success) {
						std::printf("%s REST   request %llu failed: error=%d status=%u\n", stamp().c_str(),
							    static_cast<unsigned long long>(n), static_cast<int>(r.error), r.status);
					}
					rest.complete_one();
				});
			}
			std::printf("%s REST   issued=%llu completed=%llu timed_out=%llu errors=%llu outstanding=%llu\n",
				    stamp().c_str(), static_cast<unsigned long long>(rest.issued.load()),
				    static_cast<unsigned long long>(rest.completed.load()),
				    static_cast<unsigned long long>(rest.timed_out.load()),
				    static_cast<unsigned long long>(rest.errors.load()),
				    static_cast<unsigned long long>(rest.outstanding()));
			std::fflush(stdout);
		}, 1);
	}

	bot.start(dpp::st_return);
	std::this_thread::sleep_for(std::chrono::seconds(seconds));
	if (rest_per_sec > 0) {
		{
			std::lock_guard issuing(rest.issue_mutex);
			rest.stopping = true;
		}
		const uint64_t target = rest.issued.load();
		{
			/* Every request has a timeout, so this ends well before the deadline unless one was lost */
			std::unique_lock lock(rest.done_mutex);
			rest.done_cv.wait_for(lock, std::chrono::seconds(rest_timeout_s * 3),
					      [&rest, target] { return rest.completed.load() >= target; });
		}
		std::printf("%s REST   final: issued=%llu completed=%llu timed_out=%llu errors=%llu never_completed=%llu\n",
			    stamp().c_str(), static_cast<unsigned long long>(target),
			    static_cast<unsigned long long>(rest.completed.load()),
			    static_cast<unsigned long long>(rest.timed_out.load()),
			    static_cast<unsigned long long>(rest.errors.load()),
			    static_cast<unsigned long long>(target > rest.completed.load() ? target - rest.completed.load() : 0));
	}
	std::printf("%s CLIENT fixture time is up, shutting down\n", stamp().c_str());
	std::fflush(stdout);
	bot.shutdown();
	return 0;
}
