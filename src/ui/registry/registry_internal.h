#ifndef REGISTRY_INTERNAL_H
#define REGISTRY_INTERNAL_H

/* registry_internal.h — private to src/ui/registry/. NOT a public header.
 *
 * File map:
 *   registry_json.c   tokenizer only (jskip / jchar / jstring)
 *   registry_load.c   apps.json shape -> registry, plus file loading
 *   registry_query.c  count / get / default / find / free
 *
 * The registry is the device's source of truth: malformed input is rejected
 * outright rather than partially accepted.
 */

#include "registry.h"

#include <stddef.h>

struct registry {
    registry_app *apps;
    size_t count;
    size_t cap;
};

/* --- tokenizer (registry_json.c) --- */

typedef struct jp {
    const char *s;
    const char *p;
    int err;
} jp;

void jskip(jp *j);
int jchar(jp *j, char c);      /* consume c if next (after space); 0 if not */
char *jstring(jp *j);          /* malloc'd string body; NULL on error */
void jvalue(jp *j);            /* skip any JSON value whole (scalar/object/array) */
int reg_add(registry *r, registry_app **out);

/* One app object, cursor already on '{' (registry_app.c). 0 on success. */
int reg_load_app(jp *j, registry *r);

#endif /* REGISTRY_INTERNAL_H */
