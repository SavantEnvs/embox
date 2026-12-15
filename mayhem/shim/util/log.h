/* shim: embox logging -> silent */
#ifndef MAYHEM_SHIM_UTIL_LOG_H
#define MAYHEM_SHIM_UTIL_LOG_H
/* embox headers pull errno.h in transitively; host ones do not */
#include <errno.h>
#define log_error(...)   ((void)0)
#define log_warning(...) ((void)0)
#define log_info(...)    ((void)0)
#define log_debug(...)   ((void)0)
#endif
