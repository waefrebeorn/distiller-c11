/* file_read.c — the one whole-file reader.
 *
 * Deliberately strict: an empty file and an oversized file are both failures,
 * because every caller in this tree wants content (a registry to parse, a PNG to
 * decode, a frame to show) and an empty buffer would be reported as a parse
 * error somewhere further away from the real cause.
 */

#include "io/file_read.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int file_read_all(const char *path, size_t max_bytes, uint8_t **out, size_t *len,
                  char *err, size_t errcap)
{
    if (path == NULL || out == NULL || len == NULL) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "bad arguments");
        }
        return -1;
    }
    *out = NULL;
    *len = 0;

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "%s: %s", path, strerror(errno));
        }
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "%s: seek failed", path);
        }
        fclose(f);
        return -1;
    }
    const long sz = ftell(f);
    if (sz <= 0 || (size_t)sz > max_bytes) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "%s: size %ld out of range (max %zu)", path, sz,
                     max_bytes);
        }
        fclose(f);
        return -1;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "%s: rewind failed", path);
        }
        fclose(f);
        return -1;
    }
    uint8_t *buf = malloc((size_t)sz + 1);
    if (buf == NULL) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "out of memory (%ld bytes)", sz);
        }
        fclose(f);
        return -1;
    }
    const size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) {
        if (err != NULL && errcap > 0) {
            snprintf(err, errcap, "%s: short read (%zu of %ld)", path, got, sz);
        }
        free(buf);
        return -1;
    }
    buf[got] = 0; /* text callers use it as a string */
    *out = buf;
    *len = got;
    return 0;
}
