// Minimal D++ bot for the gateway fixture: logs everything D++ says, with
// timestamps, plus one STATE line a second describing shard 0's heartbeat
// bookkeeping, from a cluster timer (the event loop's own thread).
//
//   client SECONDS
//
// Exits after SECONDS via cluster::shutdown(), so ASan/UBSan get a normal
// teardown to report on.

#include <dpp/dpp.h>

#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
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

	bot.start(dpp::st_return);
	std::this_thread::sleep_for(std::chrono::seconds(seconds));
	std::printf("%s CLIENT fixture time is up, shutting down\n", stamp().c_str());
	std::fflush(stdout);
	bot.shutdown();
	return 0;
}
