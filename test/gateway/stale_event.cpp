/*
 * Deterministic check that D++'s epoll engine does not hand a stale event to a
 * socket that reused its fd number within one epoll_wait batch.
 *
 *   stale_event
 *
 * Two socketpairs, A and B, are registered and both made readable, so a single
 * process_events() call gets both events in one batch. Whichever handler runs
 * first closes the other socket through the engine and dup2()s a new socket
 * onto the same number, registering it with a "new" handler. The other socket's
 * event is still in the batch: if the engine dispatches it by fd number alone,
 * the new handler runs for an event that was never its own.
 *
 * Then a live event for the new socket, after an update_socket() whose caller
 * copy has generation 0, must reach the new handler exactly once.
 *
 * Exits 0 on pass, 1 on fail.
 */

#include <dpp/dpp.h>

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace {

struct state {
	dpp::socket_engine_base* engine{nullptr};
	int a{-1};
	int b{-1};
	bool replaced{false};
	int reused_fd{-1};
	int new_peer{-1};
	int old_calls{0};
	int new_calls{0};
};

void nonblocking(int fd) {
	fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
}

void drain(int fd) {
	char buf[64];
	while (read(fd, buf, sizeof buf) > 0) {
	}
}

/* The test predates socket_events::generation: zero it only where it exists */
template <typename T>
void zero_generation(T& e) {
	if constexpr (requires { e.generation; }) {
		e.generation = 0;
	}
}

dpp::socket_events new_events(state& st, int fd) {
	return dpp::socket_events(fd, dpp::WANT_READ | dpp::WANT_ERROR, [&st](dpp::socket fd, const dpp::socket_events&) {
		st.new_calls++;
		std::printf("new handler called on fd=%d\n", fd);
		drain(fd);
	});
}

dpp::socket_events old_events(state& st, int fd) {
	return dpp::socket_events(fd, dpp::WANT_READ | dpp::WANT_ERROR, [&st](dpp::socket fd, const dpp::socket_events&) {
		st.old_calls++;
		std::printf("old handler called on fd=%d\n", fd);
		drain(fd);
		if (st.replaced) {
			return;
		}
		/* Replace the other socket, keeping its fd number, while its event is still in this batch */
		st.replaced = true;
		const int other = fd == st.a ? st.b : st.a;
		st.engine->delete_socket(other);
		close(other);
		int n[2];
		if (socketpair(AF_UNIX, SOCK_STREAM, 0, n) < 0) {
			std::perror("socketpair");
			return;
		}
		/* The kernel usually hands back the number just closed; force it if not */
		if (n[0] != other) {
			if (dup2(n[0], other) < 0) {
				std::perror("dup2");
				return;
			}
			close(n[0]);
		}
		nonblocking(other);
		st.reused_fd = other;
		st.new_peer = n[1];
		st.engine->register_socket(new_events(st, other));
		std::printf("replaced fd=%d with a new socket\n", other);
	});
}

}

int main() {
	dpp::cluster bot("stale-event-token", 0, dpp::NO_SHARDS);
	std::mutex log_mutex;
	std::vector<std::string> logs;
	bot.on_log([&](const dpp::log_t& e) {
		std::lock_guard lock(log_mutex);
		std::printf("LOG %s: %s\n", dpp::utility::loglevel(e.severity).c_str(), e.message.c_str());
		logs.push_back(e.message);
	});

	state st;
	st.engine = bot.socketengine.get();
	int pa[2];
	int pb[2];
	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pa) < 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, pb) < 0) {
		std::perror("socketpair");
		return 1;
	}
	st.a = pa[0];
	st.b = pb[0];
	nonblocking(st.a);
	nonblocking(st.b);
	st.engine->register_socket(old_events(st, st.a));
	st.engine->register_socket(old_events(st, st.b));

	/* Both readable before the engine looks: one epoll_wait returns both */
	if (write(pa[1], "x", 1) != 1 || write(pb[1], "x", 1) != 1) {
		std::perror("write");
		return 1;
	}
	st.engine->process_events();

	auto stale_logs = [&] {
		std::lock_guard lock(log_mutex);
		int n = 0;
		for (const auto& l : logs) {
			n += l.find("Stale epoll event") != std::string::npos ? 1 : 0;
		}
		return n;
	};

	bool pass = true;
	std::printf("batch: old_calls=%d new_calls=%d stale_warnings=%d\n", st.old_calls, st.new_calls, stale_logs());
	if (!st.replaced) {
		std::printf("FAIL: no handler ran, so nothing was replaced\n");
		return 1;
	}
	if (st.new_calls != 0) {
		std::printf("FAIL: the new socket's handler got the old socket's stale event\n");
		pass = false;
	}
	if (stale_logs() != 1) {
		std::printf("FAIL: expected one \"Stale epoll event\" warning\n");
		pass = false;
	}

	/* A live event for the new socket must still arrive, after an update whose copy says generation 0 */
	dpp::socket_events update = new_events(st, st.reused_fd);
	zero_generation(update);
	st.engine->update_socket(update);
	const int before = st.new_calls;
	if (write(st.new_peer, "y", 1) != 1) {
		std::perror("write");
		return 1;
	}
	st.engine->process_events();
	std::printf("live: new_calls %d -> %d\n", before, st.new_calls);
	if (st.new_calls != before + 1) {
		std::printf("FAIL: a live event for the new socket was not delivered exactly once\n");
		pass = false;
	}

	st.engine->delete_socket(st.a == st.reused_fd ? st.b : st.a);
	st.engine->delete_socket(st.reused_fd);
	std::printf("%s\n", pass ? "PASS" : "FAIL");
	return pass ? 0 : 1;
}
