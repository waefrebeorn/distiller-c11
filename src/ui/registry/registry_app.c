/* registry_app.c - one app object: the fields the device actually uses.
 *
 * Split from registry_load.c because this is where the field mapping lives and
 * it is the half that changes when the registry schema grows: id/name/type/
 * endpoint for the old shape, local/web/category/origin for the cohesive one.
 * Unknown fields are skipped by value, never fatal.
 */

#include "registry_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_str(char *dst, size_t cap, const char *src)
{
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

/* One app object, cursor already on '{'. 0 on success. */
int reg_load_app(jp *j, registry *r)
{
    registry_app *a = NULL;
    if (!jchar(j, '{') || reg_add(r, &a) != 0) {
        return -1;
    }
    if (jchar(j, '}')) { /* empty object: legal, every field stays blank */
        return 0;
    }
    for (;;) {
        char *fk = jstring(j);
        if (fk == NULL) {
            return -1;
        }
        if (!jchar(j, ':')) {
            free(fk);
            return -1;
        }
        jskip(j);
        if (*j->p == '"') {
            char *v = jstring(j);
            if (v == NULL) {
                free(fk);
                return -1;
            }
            if (strcmp(fk, "id") == 0) {
                set_str(a->id, sizeof(a->id), v);
            } else if (strcmp(fk, "name") == 0) {
                set_str(a->name, sizeof(a->name), v);
            } else if (strcmp(fk, "type") == 0) {
                set_str(a->type, sizeof(a->type), v);
            } else if (strcmp(fk, "endpoint") == 0) {
                set_str(a->endpoint, sizeof(a->endpoint), v);
            } else if (strcmp(fk, "local") == 0) {
                set_str(a->local, sizeof(a->local), v);
            } else if (strcmp(fk, "web") == 0) {
                set_str(a->web, sizeof(a->web), v);
            } else if (strcmp(fk, "category") == 0) {
                set_str(a->category, sizeof(a->category), v);
            } else if (strcmp(fk, "origin") == 0) {
                set_str(a->origin, sizeof(a->origin), v);
            }
            free(v);
        } else if (strncmp(j->p, "true", 4) == 0) {
            if (strcmp(fk, "default") == 0) {
                a->is_default = 1;
            }
            j->p += 4;
        } else {
            jvalue(j); /* false, null, number, object, array */
        }
        free(fk);
        if (jchar(j, '}')) {
            return 0;
        }
        if (!jchar(j, ',')) {
            return -1;
        }
    }
}
