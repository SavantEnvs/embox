/* embox PNG decoder (src/lib/png/png.c): chunk walk, own inflate/Huffman, unfilter. */
#include <stdint.h>
#include <string.h>
#include <lib/png.h>
#include "tmpfile.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	char path[4096];
	struct png png;
	if (mayhem_write_tmp(data, size, path, sizeof path)) return 0;
	memset(&png, 0, sizeof png);
	if (png_load(path, &png) == 0) {
		png_unload(&png);
	}
	unlink(path);
	return 0;
}
