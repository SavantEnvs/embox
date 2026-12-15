/* embox DNS resolver (src/net/lib/dns/dns.c) through dns_query(), as gethostbyname() and
 * nslookup call it: an A query for a fixed name, then the reply is parsed (header, question,
 * answer/authority/additional RRs, compressed names, per-type rdata).
 * The input is the nameserver's reply datagram. The resolver's UDP socket is mocked at the
 * libc boundary (linked with -Wl,--wrap=connect,send,recv,setsockopt): connect/setsockopt/send
 * succeed without network, the first recv returns the input, later ones fail (as the real
 * SO_RCVTIMEO timeout would), which ends the resolver's retry loop. */
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <net/lib/dns.h>

static const uint8_t *g_data;
static size_t g_size;
static int g_delivered;

int __wrap_connect(int fd, const struct sockaddr *a, socklen_t l) { (void)fd; (void)a; (void)l; return 0; }
int __wrap_setsockopt(int fd, int lvl, int opt, const void *v, socklen_t l) {
	(void)fd; (void)lvl; (void)opt; (void)v; (void)l; return 0;
}
ssize_t __wrap_send(int fd, const void *buf, size_t len, int flags) { (void)fd; (void)buf; (void)flags; return (ssize_t)len; }
ssize_t __wrap_recv(int fd, void *buf, size_t len, int flags) {
	(void)fd; (void)flags;
	if (g_delivered) { errno = EAGAIN; return -1; }
	g_delivered = 1;
	size_t n = g_size < len ? g_size : len;
	memcpy(buf, g_data, n);
	return (ssize_t)n;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	struct dns_result result;
	g_data = data; g_size = size; g_delivered = 0;
	memset(&result, 0, sizeof result);
	if (dns_query("embox.org", DNS_RR_TYPE_A, DNS_RR_CLASS_IN, &result) == 0) {
		dns_result_free(&result);
	}
	return 0;
}
