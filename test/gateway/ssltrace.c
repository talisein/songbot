/* LD_PRELOAD shim for the gateway fixture: logs every SSL_read, SSL_write,
 * SSL_shutdown and SSL_get_error call D++ makes, with its return value and the
 * head of the thread's OpenSSL error queue (ERR_peek_error), as SSLTRACE lines
 * timestamped like client.cpp's, so they sort into merged.log.
 *
 *   gcc -O1 -shared -fPIC -o /tmp/ssltrace.so test/gateway/ssltrace.c -ldl
 *   CLIENT_WRAPPER="env ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:verify_asan_link_order=0 LD_PRELOAD=/tmp/ssltrace.so" \
 *       test/gateway/run.sh 30 --hb-interval 5000 --ack-for 10 --after-ack close
 *
 * The client is built with ASan, which insists on loading first;
 * verify_asan_link_order=0 lets the shim be preloaded anyway. Add
 * "strace -f -tt -e trace=epoll_ctl,epoll_wait -o FILE" after LD_PRELOAD=... to
 * see the epoll events each call ran under. This is how the OpenSSL 3.5
 * stale-error rescue of 10.1.6 was traced (2026-12-13). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

typedef struct ssl_st SSL;

static void stamp(char *out, size_t n) {
	struct timeval tv;
	gettimeofday(&tv, NULL);
	struct tm tm;
	localtime_r(&tv.tv_sec, &tm);
	char buf[16];
	strftime(buf, sizeof buf, "%H:%M:%S", &tm);
	snprintf(out, n, "%s.%03ld", buf, (long)(tv.tv_usec / 1000));
}

static unsigned long peek(void) {
	static unsigned long (*f)(void);
	if (!f) f = (unsigned long (*)(void))dlsym(RTLD_DEFAULT, "ERR_peek_error");
	return f ? f() : 0;
}

#define LOG(...) do { char t[32]; stamp(t, sizeof t); printf("%s SSLTRACE ", t); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

static const char *errname(int e) {
	switch (e) {
	case 0: return "NONE"; case 1: return "SSL"; case 2: return "WANT_READ";
	case 3: return "WANT_WRITE"; case 5: return "SYSCALL"; case 6: return "ZERO_RETURN";
	default: return "?";
	}
}

int SSL_read(SSL *s, void *buf, int num) {
	static int (*real)(SSL *, void *, int);
	if (!real) real = dlsym(RTLD_NEXT, "SSL_read");
	unsigned long before = peek();
	int r = real(s, buf, num);
	LOG("SSL_read -> %d (err queue head before 0x%lx, after 0x%lx)", r, before, peek());
	return r;
}

int SSL_write(SSL *s, const void *buf, int num) {
	static int (*real)(SSL *, const void *, int);
	if (!real) real = dlsym(RTLD_NEXT, "SSL_write");
	int r = real(s, buf, num);
	LOG("SSL_write(%d bytes) -> %d (err queue head after 0x%lx)", num, r, peek());
	return r;
}

int SSL_shutdown(SSL *s) {
	static int (*real)(SSL *);
	if (!real) real = dlsym(RTLD_NEXT, "SSL_shutdown");
	int r = real(s);
	LOG("SSL_shutdown -> %d (err queue head after 0x%lx)", r, peek());
	return r;
}

int SSL_get_error(const SSL *s, int ret) {
	static int (*real)(const SSL *, int);
	if (!real) real = dlsym(RTLD_NEXT, "SSL_get_error");
	unsigned long head = peek();
	int e = real(s, ret);
	LOG("SSL_get_error(ret=%d) -> %s (err queue head 0x%lx)", ret, errname(e), head);
	return e;
}
