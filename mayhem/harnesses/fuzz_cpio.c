/* embox initfs cpio (newc) parser (src/fs/driver/initfs/initfs_cpio.c), driven the way
 * initfs walks an archive: cpio_parse_entry() until it returns NULL, touching each entry.
 * initfs archives are NUL-terminated in memory (linked in as a blob followed by padding),
 * so the copy is NUL-padded; walking stops once an entry points outside the input.
 * That bound is the harness's, not initfs's: initfs's walkers (initfs_inode_ops.c) trust the
 * archive linked into the image and would keep reading. Stopping there keeps overreads past
 * the input reported inside cpio_parse_newc (initfs_cpio.c:109/113 pointer overflow) rather
 * than as harness-frame reads of a NUL-padded buffer the real image never ends with.
 * The seeds alone cover every line and branch of initfs_cpio.c. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <cpio.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	char *buf = malloc(size + 1);
	if (!buf) return 0;
	memcpy(buf, data, size);
	buf[size] = '\0';
	const char *end = buf + size;
	const char *p = buf;
	struct cpio_entry e;
	volatile unsigned sum = 0;
	/* cpio_parse_entry reads a fixed 110-byte newc header */
	while (p && p + 110 <= end) {
		memset(&e, 0, sizeof e);
		char *next = cpio_parse_entry(p, &e);
		if (!next) break;
		if (e.name < buf || e.name > end || e.name_len > (size_t)(end - e.name)) break;
		for (size_t i = 0; i < e.name_len; i++) sum += (unsigned char)e.name[i];
		if (e.data < buf || e.data > end || e.size > (size_t)(end - e.data)) break;
		for (size_t i = 0; i < e.size; i++) sum += (unsigned char)e.data[i];
		if (next <= p || next > end) break;
		p = next;
	}
	free(buf);
	return 0;
}
