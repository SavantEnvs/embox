/* embox httpd request reader + parser, through httpd_build_request()
 * (src/cmds/net/httpd/httpd_parselib2.c -> httpd_parselib.c), the call httpd.c makes on each
 * accepted connection: read the header up to "\r\n\r\n" from the client socket into a 1024-byte
 * buffer (httpd.c BUFF_SZ), then parse the request line, URI, query and headers.
 * The client socket is a pipe carrying the input; a pipe holds 64 KiB, more than the reader can
 * consume, so longer inputs are cut there. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <net/util/httpd.h>

#define BUFF_SZ 1024
#define PIPE_CAP 65536

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	int fds[2];
	struct client_info ci;
	struct http_req hreq;
	char *buf;

	if (pipe(fds)) return 0;
	if (size > PIPE_CAP) size = PIPE_CAP;
	size_t off = 0;
	while (off < size) {
		ssize_t n = write(fds[1], data + off, size - off);
		if (n <= 0) break;
		off += (size_t)n;
	}
	close(fds[1]);

	buf = malloc(BUFF_SZ);
	memset(&ci, 0, sizeof ci);
	ci.ci_sock = fds[0];
	ci.ci_basedir = "/";
	httpd_build_request(&ci, &hreq, buf, BUFF_SZ);
	free(buf);
	close(fds[0]);
	return 0;
}
