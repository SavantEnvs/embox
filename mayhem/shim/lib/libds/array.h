/* shim: spread arrays are a linker-script facility; only declarations are used here */
#ifndef ARRAY_SPREAD_DECLARE
#define ARRAY_SPREAD_DECLARE(t, n) extern t n[]
#endif
