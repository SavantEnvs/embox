/* embox shell command-line tokenizer (src/lib/shell/tokenizer.c), set up exactly as tish does
 * for every line it runs (tish_cdata_fill in src/cmds/shell/tish.c): reject lines of
 * SHELL_INPUT_BUFF_SZ or more characters, copy the line into a SHELL_INPUT_BUFF_SZ buffer, and
 * tokenize into an argv of (SHELL_INPUT_BUFF_SZ + 1) / 2 slots. SHELL_INPUT_BUFF_SZ is the
 * shell_registry input_buff_sz option, 128 by default (src/cmds/shell/Mybuild). The line comes
 * from readline as a C string, so the input is cut at its first NUL. Both arrays are heap
 * allocations of exactly those sizes so ASan sees any overrun. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <cmd/cmdline.h>

#define SHELL_INPUT_BUFF_SZ 128

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	char *line = malloc(size + 1);
	memcpy(line, data, size);
	line[size] = '\0';
	if (strlen(line) >= SHELL_INPUT_BUFF_SZ) { free(line); return -1; }

	char *cmdline_buf = malloc(SHELL_INPUT_BUFF_SZ);
	char **argv = malloc(sizeof(char *) * ((SHELL_INPUT_BUFF_SZ + 1) / 2));
	strcpy(cmdline_buf, line);
	int argc = cmdline_tokenize(cmdline_buf, argv);
	volatile size_t total = 0;
	for (int i = 0; i < argc; i++) {
		if (argv[i]) total += strlen(argv[i]);
	}
	free(argv);
	free(cmdline_buf);
	free(line);
	return 0;
}
