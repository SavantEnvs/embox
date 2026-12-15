#!/usr/bin/env bash
# mayhem/build.sh — embox fuzz harnesses + functional selftest.
#
# embox is an RTOS whose image is a relocatable kernel link with its own libc, linker script and
# Mybuild-generated headers, so it cannot be built with ASan/libFuzzer. Instead each harness compiles
# the embox parser source(s) it fuzzes directly against host libc, with the small header shims in
# mayhem/shim/ standing in for kernel-only facilities (logging, printk, dlist module selection).
# The parser sources themselves are compiled unmodified with $SANITIZER_FLAGS.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
cd "$SRC"

OUT="$SRC/mayhem/out"
mkdir -p "$OUT"
INC=(-I"$SRC/mayhem/shim" -D_GNU_SOURCE -w)

# target name -> embox sources it fuzzes
declare -A SOURCES=(
	[png]="src/lib/png/png.c src/lib/file_format/file_format.c"
	[cpio]="src/fs/driver/initfs/initfs_cpio.c"
	[httpd]="src/cmds/net/httpd/httpd_parselib.c src/cmds/net/httpd/httpd_parselib2.c"
	[bootp]="src/net/lib/bootp.c"
	[tokenizer]="src/lib/shell/tokenizer.c"
	[dns]="src/net/lib/dns/dns.c src/net/lib/dns/dns_fixed.c"
)
# extra link flags per target: fuzz_dns mocks the resolver's UDP socket at the libc boundary
declare -A LDEXTRA=(
	[dns]="-Wl,--wrap=connect,--wrap=send,--wrap=recv,--wrap=setsockopt"
)

FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
$CC $FLAGS -c mayhem/lsan_off.c -o "$OUT/lsan_off.o"
$CC $FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# Each target is compiled twice: with libFuzzer's coverage instrumentation (fuzzer-no-link) for
# the fuzz binary, and without it for the -standalone reproducer (which must also link when
# SANITIZER_FLAGS is explicitly empty).
build_objs() { # <target> <variant> <extra compile flags...>
	local t="$1" v="$2"; shift 2
	OBJS=()
	local s o extra
	for s in ${SOURCES[$t]} "mayhem/harnesses/fuzz_$t.c"; do
		o="$OUT/$v/${t}_$(basename "$s" .c).o"
		extra=""
		# bootp.c casts packet bytes to wider types at arbitrary offsets (benign on the
		# x86 hosts embox's usermode/x86 targets run on); UBSan's alignment check would fire on
		# every input there, so only that one check is relaxed, only for that file.
		# dns.c's name_to_label() computes `dot + 1` with dot == NULL after the last label of every
		# query it formats (the value is never used); UBSan's pointer-overflow check would abort
		# every input before the reply is read, so that one check is relaxed for dns.c only.
		case "$s" in
			src/net/lib/bootp.c) extra="-fno-sanitize=alignment" ;;
			src/net/lib/dns/dns.c) extra="-fno-sanitize=pointer-overflow" ;;
		esac
		$CC $FLAGS "$@" $extra "${INC[@]}" -c "$s" -o "$o"
		OBJS+=("$o")
	done
}
mkdir -p "$OUT/fuzz" "$OUT/standalone"
for t in "${!SOURCES[@]}"; do
	build_objs "$t" fuzz -fsanitize=fuzzer-no-link
	$CC $FLAGS $LIB_FUZZING_ENGINE "${OBJS[@]}" "$OUT/lsan_off.o" ${LDEXTRA[$t]:-} -o "$SRC/fuzz_$t"
	build_objs "$t" standalone
	$CC $FLAGS "$OUT/standalone_main.o" "${OBJS[@]}" "$OUT/lsan_off.o" ${LDEXTRA[$t]:-} -o "$SRC/fuzz_$t-standalone"
done

# Functional selftest (normal flags, no sanitizers): known inputs -> asserted decoded values.
$CC -O2 $COVERAGE_FLAGS "${INC[@]}" mayhem/selftest/selftest.c \
	src/lib/png/png.c src/lib/bmp/bmp.c src/lib/file_format/file_format.c \
	src/fs/driver/initfs/initfs_cpio.c src/cmds/net/httpd/httpd_parselib.c src/cmds/net/httpd/httpd_parselib2.c \
	src/net/lib/snmp/snmp.c src/net/lib/bootp.c src/lib/shell/tokenizer.c \
	-o "$OUT/embox_selftest"

# Upstream's own unit suite, exactly as upstream CI builds it (`make confload-x86/test/units && make`),
# with the project's normal flags (templates/x86/test/units/build.conf: host gcc -m32 -O0). It builds
# in embox's own gitignored conf/ and build/ trees, separate from mayhem/out. The base's clang
# CC/CFLAGS are dropped so embox uses its own toolchain settings. The extbld packages it would
# download (acpica, openlibm) are copied from the image cache into embox's download/ dir under the
# names embox looks for (<name>-<ver>.tar.gz); embox still checks their md5.
mkdir -p download
for pkg in acpica-R06_28_23 openlibm-0.8.8; do
	[ -f "download/$pkg.tar.gz" ] || cp "/opt/toolchains/deps/$pkg/$pkg.tar.gz" download/
done
env -u CC -u CXX -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS make confload-x86/test/units
env -u CC -u CXX -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS make -j"$MAYHEM_JOBS"
test -s build/base/bin/embox
