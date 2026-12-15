/* shim: the subset of embox's intrusive doubly linked list snmp.c uses, for a host build
 * (the real header selects its implementation through Mybuild-generated module headers). */
#ifndef MAYHEM_SHIM_DLIST_H
#define MAYHEM_SHIM_DLIST_H
#include <stddef.h>
struct dlist_head { struct dlist_head *next, *prev; };
static inline void dlist_init(struct dlist_head *h) { h->next = h->prev = h; }
static inline void dlist_head_init(struct dlist_head *h) { h->next = h->prev = h; }
static inline void dlist_add_prev(struct dlist_head *n, struct dlist_head *list) {
	n->prev = list->prev; n->next = list; list->prev->next = n; list->prev = n;
}
#define dlist_entry(p, type, m) ((type *)((char *)(p) - offsetof(type, m)))
#define dlist_foreach_entry(e, head, m) \
	for (e = dlist_entry((head)->next, __typeof__(*e), m); &e->m != (head); \
	     e = dlist_entry(e->m.next, __typeof__(*e), m))
#endif
