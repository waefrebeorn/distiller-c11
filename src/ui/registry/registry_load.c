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
                if (reg_load_app(&j, r) != 0) {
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
