/* registry_load.c — apps.json shape into a registry, from a string or a file.
 *
 * Shape: {"version": N, "apps": [{"id","name","type","endpoint","default"},...]}
 * Anything else is rejected (NULL) rather than silently accepted — the
 * registry is the device's source of truth.
 */

#include "registry_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int reg_add(registry *r, registry_app **out)
{
    if (r->count == r->cap) {
        size_t ncap = r->cap ? r->cap * 2 : 8;
        registry_app *na = realloc(r->apps, ncap * sizeof(registry_app));
        if (na == NULL) {
            return -1;
        }
        r->apps = na;
        r->cap = ncap;
    }
    registry_app *a = &r->apps[r->count];
    memset(a, 0, sizeof(*a));
    r->count++;
    *out = a;
    return 0;
}

/* One app object, cursor already on '{'. 0 on success. */
static int load_app(jp *j, registry *r)
{
    registry_app *a = NULL;
    if (!jchar(j, '{') || reg_add(r, &a) != 0) {
        return -1;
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
                snprintf(a->id, sizeof(a->id), "%s", v);
            } else if (strcmp(fk, "name") == 0) {
                snprintf(a->name, sizeof(a->name), "%s", v);
            } else if (strcmp(fk, "type") == 0) {
                snprintf(a->type, sizeof(a->type), "%s", v);
            } else if (strcmp(fk, "endpoint") == 0) {
                snprintf(a->endpoint, sizeof(a->endpoint), "%s", v);
            }
            free(v);
        } else if (strncmp(j->p, "true", 4) == 0) {
            if (strcmp(fk, "default") == 0) {
                a->is_default = 1;
            }
            j->p += 4;
        } else {
            /* number or false: skip the token */
            while (*j->p && *j->p != ',' && *j->p != '}') {
                j->p++;
            }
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

registry *registry_load(const char *json)
{
    if (json == NULL) {
        return NULL;
    }
    registry *r = calloc(1, sizeof(*r));
    if (r == NULL) {
        return NULL;
    }
    jp j = { json, json, 0 };
    if (!jchar(&j, '{')) {
        goto fail;
    }
    /* Optional leading "version" field: skip its value. */
    if (jchar(&j, '"')) {
        j.p--;
        char *k = jstring(&j);
        if (k == NULL || !jchar(&j, ':')) {
            free(k);
            goto fail;
        }
        free(k);
        jskip(&j);
        while (*j.p && *j.p != ',' && *j.p != '}') {
            j.p++;
        }
        if (!jchar(&j, ',')) {
            goto fail;
        }
    }
    /* Required "apps" array. */
    char *k = jstring(&j);
    if (k == NULL || strcmp(k, "apps") != 0) {
        free(k);
        goto fail;
    }
    free(k);
    if (!jchar(&j, ':') || !jchar(&j, '[')) {
        goto fail;
    }
    for (;;) {
        jskip(&j);
        if (*j.p == ']') {
            j.p++;
            break;
        }
        if (load_app(&j, r) != 0) {
            goto fail;
        }
        jskip(&j);
        if (*j.p == ',') {
            j.p++;
            continue;
        }
        if (*j.p == ']') {
            j.p++;
            break;
        }
        goto fail;
    }
    jskip(&j);
    if (*j.p != '}') {
        goto fail;
    }
    return r;

fail:
    registry_free(r);
    return NULL;
}

registry *registry_load_file(const char *path)
{
    if (path == NULL) {
        return NULL;
    }
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > (1L << 20)) { /* 1 MiB ceiling */
        fclose(f);
        return NULL;
    }
    char *buf = malloc((size_t)sz + 1);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    registry *r = registry_load(buf);
    free(buf);
    return r;
}
