/* io/netpbm.c — write a greyscale or bilevel image for inspection.
 *
 * These files exist to be looked at with the usual viewers when a panel render is
 * wrong, so they are written plainly: header, then one fwrite, then close. The
 * header is ASCII, which is what every netpbm reader expects for P4/P5.
 */

#include "io/netpbm.h"

#include <stdio.h>
#include <string.h>

static int fail(char *err, size_t errlen, const char *path, const char *why)
{
    if (err != NULL && errlen > 0) {
        snprintf(err, errlen, "%s: %s", path, why);
    }
    return -1;
}

static int write_header(FILE *f, const char *magic, size_t w, size_t h,
                        const char *maxval)
{
    if (fprintf(f, "%s\n%zu %zu\n", magic, w, h) < 0) {
        return -1;
    }
    if (maxval != NULL && fprintf(f, "%s\n", maxval) < 0) {
        return -1;
    }
    return 0;
}

int netpbm_write_pgm(const char *path, const uint8_t *gray, size_t w, size_t h,
                     char *err, size_t errlen)
{
    if (path == NULL || gray == NULL || w == 0 || h == 0) {
        return fail(err, errlen, path != NULL ? path : "(null)", "bad arguments");
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return fail(err, errlen, path, "cannot open for writing");
    }
    const size_t n = w * h;
    if (write_header(f, "P5", w, h, "255") != 0 || fwrite(gray, 1, n, f) != n) {
        fclose(f);
        return fail(err, errlen, path, "short write");
    }
    if (fclose(f) != 0) {
        return fail(err, errlen, path, "close failed");
    }
    return 0;
}

int netpbm_write_pbm(const char *path, const uint8_t *packed, size_t w, size_t h,
                     char *err, size_t errlen)
{
    if (path == NULL || packed == NULL || w == 0 || h == 0) {
        return fail(err, errlen, path != NULL ? path : "(null)", "bad arguments");
    }
    const size_t row_bytes = (w + 7) / 8;
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return fail(err, errlen, path, "cannot open for writing");
    }
    const size_t n = row_bytes * h;
    if (write_header(f, "P4", w, h, NULL) != 0 || fwrite(packed, 1, n, f) != n) {
        fclose(f);
        return fail(err, errlen, path, "short write");
    }
    if (fclose(f) != 0) {
        return fail(err, errlen, path, "close failed");
    }
    return 0;
}
