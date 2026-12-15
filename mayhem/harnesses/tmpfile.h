/* Write the fuzz input to a private temp file: png_load/bmp_load take a path, as embox's
 * image viewers call them on a file from the filesystem. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

static int mayhem_write_tmp(const uint8_t *data, size_t size, char *path, size_t pathlen) {
	const char *dir = getenv("TMPDIR");
	if (!dir || !*dir) dir = "/tmp";
	snprintf(path, pathlen, "%s/embox-fuzz-XXXXXX", dir);
	int fd = mkstemp(path);
	if (fd < 0) return -1;
	size_t off = 0;
	while (off < size) {
		ssize_t n = write(fd, data + off, size - off);
		if (n <= 0) { close(fd); unlink(path); return -1; }
		off += (size_t)n;
	}
	close(fd);
	return 0;
}
