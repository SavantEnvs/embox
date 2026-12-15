/* Functional selftest for the embox parsers the fuzz targets cover: each check feeds a known
 * input through the public entry point and asserts the decoded values. Prints one
 * "PASS <name>" / "FAIL <name>: <why>" line per check; test.sh counts them. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <lib/png.h>
#include <lib/bmp.h>
#include <cpio.h>
#include <net/util/httpd.h>
#include <net/lib/snmp.h>
#include <net/lib/bootp.h>
#include <cmd/cmdline.h>
#include "fixtures.h"
#include "../harnesses/tmpfile.h"

static int failed;
#define CHECK(name, cond) do { if (cond) printf("PASS %s\n", name); \
	else { printf("FAIL %s: %s\n", name, #cond); failed++; } } while (0)

static void test_png(void) {
	char path[4096]; struct png p; memset(&p, 0, sizeof p);
	if (mayhem_write_tmp(fx_png, sizeof fx_png, path, sizeof path)) { CHECK("png_load", 0); return; }
	int r = png_load(path, &p);
	unlink(path);
	CHECK("png_load", r == 0);
	if (r) return;
	CHECK("png_dims", p.width == 3 && p.height == 2);
	/* RGBA pixels: (255,0,0) (0,255,0) (0,0,255) / (10,20,30) (40,50,60) (70,80,90) */
	static const uint8_t want[] = {255,0,0, 0,255,0, 0,0,255, 10,20,30, 40,50,60, 70,80,90};
	int ok = p.image != NULL;
	unsigned bpp = p.image_size / (p.width * p.height);
	for (int i = 0; ok && i < 6; i++)
		ok = memcmp(p.image + i * bpp, want + i * 3, 3) == 0;
	CHECK("png_pixels", ok);
	png_unload(&p);
}

static void test_bmp(void) {
	char path[4096]; struct bmp b; memset(&b, 0, sizeof b);
	if (mayhem_write_tmp(fx_bmp, sizeof fx_bmp, path, sizeof path)) { CHECK("bmp_load", 0); return; }
	int r = bmp_load(path, &b);
	unlink(path);
	CHECK("bmp_load", r == 0);
	if (r) return;
	CHECK("bmp_dims", b.width == 2 && b.height == 2 && b.bits_per_pixel == 24);
	/* stored rows hold r,g,b = 1,2,3 / 4,5,6 and 7,8,9 / 10,11,12; the loader swaps to RGB */
	int ok = 0;
	for (unsigned i = 0; i + 2 < b.image_size; i += 3)
		if (b.image[i] == 1 && b.image[i+1] == 2 && b.image[i+2] == 3) ok++;
		else if (b.image[i] == 10 && b.image[i+1] == 11 && b.image[i+2] == 12) ok++;
	CHECK("bmp_pixels", ok == 2);
	bmp_unload(&b);
}

static void test_cpio(void) {
	char *buf = malloc(sizeof fx_cpio + 1);
	memcpy(buf, fx_cpio, sizeof fx_cpio); buf[sizeof fx_cpio] = 0;
	struct cpio_entry e; char *p = buf; int n = 0; int ok = 1;
	while ((p = cpio_parse_entry(p, &e))) {
		if (n == 0) ok &= e.name_len == 10 && !memcmp(e.name, "hello.txt", 9) && e.size == 6 && !memcmp(e.data, "embox!", 6) && (e.mode & 0777) == 0644;
		if (n == 1) ok &= !memcmp(e.name, "dir/a", 5) && e.size == 3 && !memcmp(e.data, "xyz", 3);
		n++;
	}
	CHECK("cpio_entries", n == 2);
	CHECK("cpio_fields", ok);
	free(buf);
}

static void test_httpd(void) {
	char req[] = "POST /cgi-bin/run?x=1&y=2 HTTP/1.1\r\nHost: a\r\nContent-Length: 4\r\n"
		"Content-Type: text/plain\r\nAuthorization: Basic Zm9v\r\n\r\nbody";
	struct http_req h; memset(&h, 0, sizeof h);
	char *body = httpd_parse_request(req, &h);
	CHECK("httpd_parse", body != NULL);
	if (!body) return;
	CHECK("httpd_method", h.method && !strcmp(h.method, "POST"));
	CHECK("httpd_uri", h.uri.target && !strcmp(h.uri.target, "/cgi-bin/run") && h.uri.query && !strcmp(h.uri.query, "x=1&y=2"));
	CHECK("httpd_headers", h.content_len && !strcmp(h.content_len, "4") && h.content_type && !strcmp(h.content_type, "text/plain")
		&& h.authorization && !strcmp(h.authorization, "Basic Zm9v"));
	CHECK("httpd_body", !strcmp(body, "body"));
}

static void test_snmp(void) {
	/* SNMPv1 get-request, community "public", id 0x2a, one varbind 1.3.6.1.2.1.1.1.0 = NULL */
	static const unsigned char pkt[] = {
		0x30, 0x26, 0x02, 0x01, 0x00, 0x04, 0x06, 'p','u','b','l','i','c',
		0xa0, 0x19, 0x02, 0x01, 0x2a, 0x02, 0x01, 0x00, 0x02, 0x01, 0x00,
		0x30, 0x0e, 0x30, 0x0c, 0x06, 0x08, 0x2b, 0x06, 0x01, 0x02, 0x01, 0x01, 0x01, 0x00,
		0x05, 0x00 };
	char snmpbuf[256] = {0}; char varbuf[128];
	struct snmp_desc d; memset(&d, 0, sizeof d);
	memcpy(snmpbuf, pkt, sizeof pkt);
	int r = snmp_parse(&d, snmpbuf, varbuf, sizeof varbuf);
	CHECK("snmp_parse", r == 0);
	CHECK("snmp_header", d.version == 0 && !strcmp(d.security, "public") && d.pdu_type == PDU_GET_REQUEST && d.id == 0x2a);
	struct varbind *v; int n = 0, ok = 0;
	dlist_foreach_entry(v, &d.varbind_list, link) {
		n++;
		ok = v->oid_len == 8 && !memcmp(v->oid, "\x2b\x06\x01\x02\x01\x01\x01\x00", 8) && v->data->type == PDU_NULL && v->data->datalen == 0;
	}
	CHECK("snmp_varbind", n == 1 && ok);
}

static void test_bootp(void) {
	struct bootphdr b; memset(&b, 0, sizeof b);
	b.op = BOOTPREPLY;
	b.yiaddr = inet_addr("10.0.2.15");
	static const uint8_t vend[] = { 99, 130, 83, 99,
		1, 4, 255, 255, 255, 0,  0,  3, 4, 10, 0, 2, 2,  5, 4, 10, 0, 2, 3,  255 };
	memcpy(b.vend, vend, sizeof vend);
	in_addr_t ip = 0;
	CHECK("bootp_ip", bootp_get_ip(&b, &ip) == 0 && ip == inet_addr("10.0.2.15"));
	CHECK("bootp_mask", bootp_get_mask(&b, &ip) == 0 && ip == inet_addr("255.255.255.0"));
	CHECK("bootp_gateway", bootp_get_gateway(&b, &ip) == 0 && ip == inet_addr("10.0.2.2"));
	CHECK("bootp_nameserver", bootp_get_nameserver(&b, &ip) == 0 && ip == inet_addr("10.0.2.3"));
	b.op = BOOTPREQUEST;
	CHECK("bootp_rejects_request", bootp_get_ip(&b, &ip) != 0);
}

static void test_tokenizer(void) {
	char line[128];
	char *argv[64];
	strcpy(line, "mount  -t vfat 'my disk' \"/mnt/a \\\"b\\\"\" x");
	int argc = cmdline_tokenize(line, argv);
	CHECK("tokenizer_argc", argc == 6);
	CHECK("tokenizer_words", argc == 6 && !strcmp(argv[0], "mount") && !strcmp(argv[1], "-t") && !strcmp(argv[2], "vfat") && !strcmp(argv[5], "x"));
	CHECK("tokenizer_quotes", argc == 6 && !strcmp(argv[3], "my disk") && !strncmp(argv[4], "/mnt/a \"b\"", 10));
	CHECK("tokenizer_argv_null", argc == 6 && argv[6] == NULL);
}

int main(void) {
	test_png(); test_bmp(); test_cpio(); test_httpd(); test_snmp(); test_bootp(); test_tokenizer();
	return failed ? 1 : 0;
}
