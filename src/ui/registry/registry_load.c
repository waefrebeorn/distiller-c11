/* registry_load.c — apps.json shape into a registry, from a string or a file.
 *
 * Shape (the cohesive `distiller-app-registry-v1`, the file both the e-ink menu
 * and the web UI read):
 *
 *   {"schema": "...", "note": "...", "devices": {...},
 *    "apps": [{"id":"wifi","name":"WIFI_SETTING","local":"app_wifi_setting.py",
 *              "web":null,"category":"system","origin":"v1-beta"}, ...],
 *    "categories": [...], "cohesion": {...}}
 *
 * Every top-level key other than "apps" is skipped by value, so the registry can
 * grow (devices, cohesion, schema) without breaking the device. Unknown app
 * fields are skipped the same way. `null` means "absent": an app with
 * `"web": null` parses as a local-only app instead of failing, because that is
 * exactly what the v1 beta apps are.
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

static void set_str(char *dst, size_t cap, const char *src)
{
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

/* One app object, cursor already on '{'. 0 on success. */
static int load_app(jp *j, registry *r)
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
    int seen_apps = 0;
    /* Walk the top-level object looking for "apps"; every other value is
     * skipped whole, so schema/devices/cohesion cannot break the parse. */
    for (;;) {
        if (jchar(&j, '}')) {
            break;
        }
        if (*j.p != '"') {
            goto fail;
        }
        char *k = jstring(&j);
        if (k == NULL || !jchar(&j, ':')) {
            free(k);
            goto fail;
        }
        if (strcmp(k, "apps") == 0) {
            free(k);
            if (!jchar(&j, '[')) {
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
            seen_apps = 1;
        } else {
            free(k);
            jvalue(&j);
        }
        if (jchar(&j, ',')) {
            continue;
        }
        if (jchar(&j, '}')) {
            break;
        }
        goto fail;
    }
    if (!seen_apps) {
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
