/* embox BOOTP/DHCP option parsing (src/net/lib/bootp.c), in the order its two callers use it:
 *  - the bootpc client on a received reply (src/cmds/net/bootpc/bootpc.c): bootp_get_ip, then
 *    bootp_get_mask, then bootp_get_gateway, each only if the previous one succeeded;
 *  - the dhcpd server on a received request (src/cmds/net/dhcpd/dhcpd.c): bootp_find_option
 *    for the DHCP message type.
 * The datagram is received into a struct bootphdr; shorter inputs leave the rest zeroed. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <net/lib/bootp.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	struct bootphdr *bph = malloc(sizeof *bph);
	struct dhcp_option opt;
	in_addr_t ip, mask, gate, ns;
	if (!bph) return 0;
	memset(bph, 0, sizeof *bph);
	memcpy(bph, data, size < sizeof *bph ? size : sizeof *bph);

	if (bootp_get_ip(bph, &ip) == 0 && bootp_get_mask(bph, &mask) == 0 &&
	    bootp_get_gateway(bph, &gate) == 0) {
		bootp_get_nameserver(bph, &ns);
	}

	memset(&opt, 0, sizeof opt);
	opt.tag = TAG_DHCP_MESS_TYPE;
	/* Mirrors dhcpd.c:86, which does `switch (opt.value[0])` right after bootp_find_option()
	 * returns 1. bootp_find_option() does not check that the option it found lies inside
	 * vend[], so opt.value can point past the end of the datagram: a fault on this line is
	 * the same embox bug as the overreads at bootp.c:135/142, seen from its caller. */
	if (bootp_find_option(bph, &opt) == 1 && opt.len >= 1) {
		volatile uint8_t t = opt.value[0];
		(void)t;
	}
	free(bph);
	return 0;
}
