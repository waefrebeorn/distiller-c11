/* registry_query.c — read-only accessors and teardown.
 *
 * Nothing here allocates; the registry owns its app array.
 */

#include "registry_internal.h"

#include <stdlib.h>
#include <string.h>

size_t registry_count(const registry *r)
{
    return r ? r->count : 0;
}

const registry_app *registry_get(const registry *r, size_t i)
{
    if (r == NULL || i >= r->count) {
        return NULL;
    }
    return &r->apps[i];
}

const registry_app *registry_default(const registry *r)
{
    if (r == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < r->count; i++) {
        if (r->apps[i].is_default) {
            return &r->apps[i];
        }
    }
    return r->count ? &r->apps[0] : NULL;
}

const registry_app *registry_find(const registry *r, const char *id)
{
    if (r == NULL || id == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < r->count; i++) {
        if (strcmp(r->apps[i].id, id) == 0) {
            return &r->apps[i];
        }
    }
    return NULL;
}

void registry_free(registry *r)
{
    if (r == NULL) {
        return;
    }
    free(r->apps);
    free(r);
}
