/* shim: Mybuild module options, with the defaults from src/net/lib/dns/Mybuild */
#define OPTION_GET(type, name) MAYHEM_OPT_##name
#define OPTION_STRING_GET(name) MAYHEM_OPT_##name
#define MAYHEM_OPT_dns_query_timeout 5000
#define MAYHEM_OPT_nameserver "8.8.8.8"
