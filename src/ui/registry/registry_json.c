/* registry_json.c — the minimal JSON tokenizer (strings, whitespace, punctuation).
 *
 * Handles exactly the shape apps.json uses. No allocation on error paths, no
 * partial recoveries: callers decide.
 */

#include "registry_internal.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void jskip(jp *j)
{
    while (*j->p && isspace((unsigned char)*j->p)) {
        j->p++;
    }
}

int jchar(jp *j, char c)
{
    jskip(j);
    if (*j->p == c) {
        j->p++;
        return 1;
    }
    return 0;
}

char *jstring(jp *j)
{
    jskip(j);
    if (*j->p != '"') {
        j->err = 1;
        return NULL;
    }
    j->p++;
    const char *start = j->p;
    while (*j->p && *j->p != '"') {
        if (*j->p == '\\') {
            j->p++; /* skip escaped char */
        }
        j->p++;
    }
    if (*j->p != '"') {
        j->err = 1;
        return NULL;
    }
    size_t len = (size_t)(j->p - start);
    char *out = malloc(len + 1);
    if (out == NULL) {
        j->err = 1;
        return NULL;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    j->p++;
    return out;
}
