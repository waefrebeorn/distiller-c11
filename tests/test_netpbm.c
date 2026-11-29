/* test_netpbm.c — the dump format is a contract with every image viewer.
 *
 * These files are how a wrong render gets looked at, so a broken header is a silent
 * trap: the pixels are right, `display` shows nothing, and the bug looks like the
 * renderer. Parse the header back and check the exact bytes rather than trusting
 * that fprintf did what the format string implies.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "io/netpbm.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static size_t slurp(const char *path, unsigned char *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    const size_t n = fread(buf, 1, cap, f);
    fclose(f);
    return n;
}

int main(void)
{
    unsigned char *buf = malloc(4096);
    if (buf == NULL) {
        return 1;
    }
    char err[160];

    /* P5: exact header, then the samples verbatim */
    {
        uint8_t gray[12] = { 0, 1, 2, 3, 4, 5, 250, 251, 252, 253, 254, 255 };
        CHECK(netpbm_write_pgm("/tmp/netpbm_test.pgm", gray, 4, 3, err,
                               sizeof(err)) == 0, "pgm write succeeds");
        const size_t n = slurp("/tmp/netpbm_test.pgm", buf, 4096);
        const char *want = "P5\n4 3\n255\n";
        CHECK(n == strlen(want) + sizeof(gray), "pgm size is header + samples");
        CHECK(memcmp(buf, want, strlen(want)) == 0, "pgm header is exactly P5");
        CHECK(memcmp(buf + strlen(want), gray, sizeof(gray)) == 0,
              "pgm samples are verbatim");
        unlink("/tmp/netpbm_test.pgm");
    }

    /* P4: 240 px wide rows are 30 bytes, MSB first, no maxval line */
    {
        uint8_t packed[30 * 2];
        memset(packed, 0xA5, sizeof(packed));
        CHECK(netpbm_write_pbm("/tmp/netpbm_test.pbm", packed, 240, 2, err,
                               sizeof(err)) == 0, "pbm write succeeds");
        const size_t n = slurp("/tmp/netpbm_test.pbm", buf, 4096);
        const char *want = "P4\n240 2\n";
        CHECK(n == strlen(want) + sizeof(packed), "pbm size is header + 30 B/row");
        CHECK(memcmp(buf, want, strlen(want)) == 0, "pbm header has no maxval");
        CHECK(memcmp(buf + strlen(want), packed, sizeof(packed)) == 0,
              "pbm rows are verbatim and MSB-first");
        unlink("/tmp/netpbm_test.pbm");
    }

    /* a width that is not a multiple of 8 still rounds up per row */
    {
        uint8_t packed[2 * 2] = { 0xFF, 0xFF, 0x00, 0x00 };
        CHECK(netpbm_write_pbm("/tmp/netpbm_test2.pbm", packed, 9, 2, err,
                               sizeof(err)) == 0, "odd width writes");
        const size_t n = slurp("/tmp/netpbm_test2.pbm", buf, 4096);
        CHECK(n == strlen("P4\n9 2\n") + 4, "9 px rounds to 2 bytes per row");
        unlink("/tmp/netpbm_test2.pbm");
    }

    /* refusals carry a reason instead of writing a half file */
    {
        CHECK(netpbm_write_pgm("/tmp/netpbm_nope/x.pgm", (const uint8_t *)"a", 1, 1,
                               err, sizeof(err)) != 0, "unwritable path fails");
        CHECK(err[0] != '\0', "failure explains itself");
        CHECK(netpbm_write_pgm(NULL, NULL, 0, 0, err, sizeof(err)) != 0,
              "null arguments fail");
        CHECK(netpbm_write_pbm("/tmp/netpbm_none.pbm", NULL, 8, 8, err,
                               sizeof(err)) != 0, "null frame fails");
        CHECK(access("/tmp/netpbm_none.pbm", F_OK) != 0,
              "no file is created on a null frame");
    }

    free(buf);
    if (failures == 0) {
        printf("test_netpbm: ALL PASS\n");
        return 0;
    }
    printf("test_netpbm: %d FAILURES\n", failures);
    return 1;
}
