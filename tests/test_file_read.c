/* test_file_read.c — the one whole-file reader.
 *
 * The failure that matters is the quiet one: a truncated read that still looks
 * like data. A registry parsed from half a file, or a PNG decoded from a partial
 * download, both surface as "invalid JSON" / "bad crc" somewhere far from the
 * real cause. So the cases here are the ceilings and the short read, not just
 * the happy path.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "io/file_read.h"

static int failures;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static int write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    const size_t n = strlen(text);
    const size_t put = fwrite(text, 1, n, f);
    fclose(f);
    return (put == n) ? 0 : -1;
}

int main(void)
{
    uint8_t *buf = NULL;
    size_t len = 0;
    char err[128] = {0};

    /* happy path: content, length, and NUL termination for text callers */
    CHECK(write_text("file_read_test.txt", "hello") == 0, "fixture written");
    CHECK(file_read_all("file_read_test.txt", 1024, &buf, &len, err, sizeof(err)) == 0,
          "small file reads");
    CHECK(len == 5, "length matches");
    CHECK(buf != NULL && memcmp(buf, "hello", 5) == 0, "content matches");
    CHECK(buf != NULL && buf[len] == 0, "buffer is NUL terminated");
    free(buf);

    /* empty file is a failure: every caller wants content */
    CHECK(write_text("file_read_empty.txt", "") == 0, "empty fixture written");
    err[0] = 0;
    CHECK(file_read_all("file_read_empty.txt", 1024, &buf, &len, err, sizeof(err)) == -1,
          "empty file refused");
    CHECK(err[0] != 0, "empty file explains itself");

    /* ceiling: refused, not truncated */
    err[0] = 0;
    CHECK(file_read_all("file_read_test.txt", 4, &buf, &len, err, sizeof(err)) == -1,
          "file over the ceiling refused");
    CHECK(err[0] != 0, "ceiling failure explains itself");

    /* missing file */
    err[0] = 0;
    CHECK(file_read_all("file_read_no_such_file", 1024, &buf, &len, err, sizeof(err)) == -1,
          "missing file refused");
    CHECK(strstr(err, "no_such_file") != NULL, "missing file names the path");

    /* bad arguments do not crash and do not leak */
    CHECK(file_read_all(NULL, 10, &buf, &len, err, sizeof(err)) == -1, "null path refused");
    CHECK(file_read_all("file_read_test.txt", 10, NULL, &len, err, sizeof(err)) == -1,
          "null out refused");

    /* a binary file keeps its exact bytes (a PNG is not text) */
    FILE *bf = fopen("file_read_bin.bin", "wb");
    if (bf != NULL) {
        const unsigned char raw[4] = {0x00, 0xFF, 0x0A, 0x00};
        fwrite(raw, 1, sizeof(raw), bf);
        fclose(bf);
    }
    CHECK(file_read_all("file_read_bin.bin", 1024, &buf, &len, err, sizeof(err)) == 0,
          "binary file reads");
    CHECK(len == 4 && buf[1] == 0xFF && buf[3] == 0x00, "binary bytes survive");
    free(buf);

    (void)unlink("file_read_test.txt");
    (void)unlink("file_read_empty.txt");
    (void)unlink("file_read_bin.bin");

    if (failures == 0) {
        printf("test_file_read: ALL PASS\n");
        return 0;
    }
    printf("test_file_read: %d FAILURES\n", failures);
    return 1;
}
