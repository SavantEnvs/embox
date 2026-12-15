/* shim: dns.h needs only the address lengths and the timing constants dns.c uses */
#ifndef IP_ADDR_LEN
#define IP_ADDR_LEN 4
#endif
#ifndef IPv6_ADDR_LEN
#define IPv6_ADDR_LEN 16
#endif
#ifndef MSEC_PER_SEC
#define MSEC_PER_SEC  1000L
#endif
#ifndef USEC_PER_MSEC
#define USEC_PER_MSEC 1000L
#endif
