/* test_zlib.c — the inflater decodes streams that zlib itself wrote.
 *
 * The inflater was split into four translation units and an inline bit reader; the
 * split was proven identical with a throwaway corpus, but a throwaway corpus does not
 * stop the next change. These streams are small enough to live in the test and were
 * produced by real zlib, so "decodes this" means "decodes what the world actually
 * sends", and the malformed cases pin the error codes down.
 */

#include <stdio.h>
#include <string.h>

#include "codec/wubu_zlib.h"

#include "test_harness.h"
#include "fixtures_zlib_streams.h"

/* stored: b'stored block, no compression at al' at level 0, 57 bytes in, 46 out */

/* fixed: b'the quick brown fox jumps over the' at level 1, 49 bytes in, 43 out */

/* dynamic: b'dynamic huffman: dynamic huffman: ' at level 6, 31 bytes in, 340 out */

/* runs: b'aaaaaaaabbbbbbbbccccccccddddddddee' at level 9, 34 bytes in, 80 out */

static void check_stream(const char *name, const unsigned char *z, size_t zlen,
                         const unsigned char *want, size_t wantlen)
{
    unsigned char out[512];
    uint32_t out_len = 0, used = 0;
    const int rc = wubu_inflate(z, (uint32_t)zlen, out, sizeof(out), &out_len, &used);
    CHECK_INT(rc, 0, name);
    CHECK_INT(out_len, (long)wantlen, name);
    CHECK_INT(used, (long)zlen, name);
    CHECK(out_len == wantlen && memcmp(out, want, wantlen) == 0, name);
}

/* a raw DEFLATE body: same encoder, no zlib header and no adler32 trailer */

static void check_raw_deflate(void)
{
    unsigned char out[128];
    uint32_t out_len = 0, used = 0;
    const int rc = wubu_inflate_raw(rawonly_z, sizeof(rawonly_z), out, sizeof(out),
                                    &out_len, &used);
    CHECK_INT(rc, 0, "raw deflate");
    CHECK_INT(out_len, sizeof(rawonly_raw), "raw deflate output length");
    CHECK(out_len == sizeof(rawonly_raw) &&
              memcmp(out, rawonly_raw, sizeof(rawonly_raw)) == 0,
          "raw deflate output bytes");
    /* a raw body is not a zlib stream: the wrapper must refuse it, not decode it
     * into nonsense */
    CHECK_INT(wubu_inflate(rawonly_z, sizeof(rawonly_z), out, sizeof(out), &out_len,
                           &used), -1, "raw deflate behind the zlib entry point");
}

static void check_refusals(void)
{
    unsigned char out[64];
    uint32_t out_len = 0, used = 0;
    const unsigned char empty[] = {0};
    const unsigned char bad_cm[] = {0x77, 0x9c, 0x03, 0x00};
    const unsigned char bad_check[] = {0x78, 0x00, 0x03, 0x00};
    const unsigned char one_byte[] = {0x78};

    CHECK_INT(wubu_inflate(empty, 0, out, sizeof(out), &out_len, &used), -1,
              "empty input");
    CHECK_INT(wubu_inflate(one_byte, sizeof(one_byte), out, sizeof(out), &out_len,
                           &used), -1, "one-byte input has no header");
    CHECK_INT(wubu_inflate(bad_cm, sizeof(bad_cm), out, sizeof(out), &out_len, &used),
              -1, "CM=7 is not deflate");
    CHECK_INT(wubu_inflate(bad_check, sizeof(bad_check), out, sizeof(out), &out_len,
                           &used), -1, "header fails the mod-31 check");

    /* output capacity is a refusal, not a truncation */
    CHECK_INT(wubu_inflate(dynamic_z, sizeof(dynamic_z), out, 8, &out_len, &used), -2,
              "a too-small destination is refused");
}

static void check_checksum(void)
{
    /* A stored block, so a flipped byte in the body changes the decoded output
     * without changing the stream's structure: exactly the corruption a checksum
     * exists for. Before the trailer was verified this returned 0. */
    unsigned char buf[sizeof(stored_z)];
    unsigned char out[128];
    uint32_t out_len = 0, used = 0;

    memcpy(buf, stored_z, sizeof(stored_z));
    buf[10] ^= 0x01;                       /* first payload byte, after the header */
    CHECK_INT(wubu_inflate(buf, sizeof(buf), out, sizeof(out), &out_len, &used), -3,
              "a corrupt payload fails the adler32");

    /* and the trailer itself: body intact, checksum byte wrong */
    memcpy(buf, stored_z, sizeof(stored_z));
    buf[sizeof(buf) - 1] ^= 0x01;
    CHECK_INT(wubu_inflate(buf, sizeof(buf), out, sizeof(out), &out_len, &used), -3,
              "a corrupt adler32 is caught");

    /* a stream whose trailer is simply absent is still accepted: that is a caller
     * handing over a body it already framed, not corruption */
    CHECK_INT(wubu_inflate(stored_z, sizeof(stored_z) - 4, out, sizeof(out), &out_len,
                           &used), 0, "a stream with no trailer decodes");
}

/* 74 bytes of gzip, written by the reference encoder with mtime 0 */

static void check_gzip(void)
{
    unsigned char buf[sizeof(gz_stream)];
    unsigned char out[256];
    uint32_t out_len = 0, used = 0;

    CHECK_INT(wubu_gunzip(gz_stream, sizeof(gz_stream), out, sizeof(out), &out_len,
                          &used), 0, "gzip decodes");
    CHECK_INT(out_len, sizeof(gz_raw), "gzip output length");
    CHECK(out_len == sizeof(gz_raw) &&
              memcmp(out, gz_raw, sizeof(gz_raw)) == 0, "gzip output bytes");

    /* the CRC32 half of the trailer */
    memcpy(buf, gz_stream, sizeof(gz_stream));
    buf[sizeof(buf) - 8] ^= 0x01;
    CHECK_INT(wubu_gunzip(buf, sizeof(buf), out, sizeof(out), &out_len, &used), -3,
              "a corrupt gzip crc is caught");

    /* the ISIZE half: catches output that is short but checksums over what it has */
    memcpy(buf, gz_stream, sizeof(gz_stream));
    buf[sizeof(buf) - 4] ^= 0x01;
    CHECK_INT(wubu_gunzip(buf, sizeof(buf), out, sizeof(out), &out_len, &used), -3,
              "a corrupt gzip isize is caught");

    /* too short to hold a header and a trailer */
    CHECK_INT(wubu_gunzip(gz_stream, 17, out, sizeof(out), &out_len, &used), -1,
              "a 17-byte gzip is refused");
}

int main(void)
{
    check_stream("stored", stored_z, sizeof(stored_z), stored_raw,
                 sizeof(stored_raw));
    check_stream("fixed", fixed_z, sizeof(fixed_z), fixed_raw,
                 sizeof(fixed_raw));
    check_stream("dynamic", dynamic_z, sizeof(dynamic_z), dynamic_raw,
                 sizeof(dynamic_raw));
    check_stream("runs", runs_z, sizeof(runs_z), runs_raw,
                 sizeof(runs_raw));
    check_raw_deflate();
    check_refusals();
    check_checksum();
    check_gzip();

    /* adler32, the zlib trailer: known values, so the check has something to check
     * against when the wrapper starts verifying it */
    CHECK_INT(wubu_adler32((const unsigned char *)"", 0), 1, "adler32 of nothing");
    CHECK_INT(wubu_adler32((const unsigned char *)"a", 1), 0x00620062,
              "adler32 of a");
    CHECK_INT(wubu_adler32((const unsigned char *)"abc", 3), 0x024d0127,
              "adler32 of abc");

    return TEST_END("test_zlib");
}
