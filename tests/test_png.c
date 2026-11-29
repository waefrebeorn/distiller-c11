/* test_png.c — the PNG decoder and the scanline filters it depends on.
 *
 * Two halves, because they fail differently:
 *   1. png_unfilter_row against hand-computed vectors for all five filters
 *      (Paeth's tie-break is the classic off-by-one that shifts an image).
 *   2. a whole embedded 4x3 RGB PNG decoded end to end, with the expected gray
 *      values produced by the SAME rgb->gray routine the decoder calls, so the
 *      test pins the wiring rather than a second copy of the formula.
 *
 * The inflater is WuBuOS's (src/codec/wubu_inflate.c): these tests also prove
 * the vendored copy handles the zlib stream inside a real PNG.
 */

#include <stdio.h>
#include <string.h>

#include "apps/gallery/png_decode.h"
#include "apps/gallery/png_filter.h"
#include "image/image.h"

#include "test_harness.h"
#include "fixtures_test_png.h"



/* The pixels the PNG above encodes, in scanline order. */
static const unsigned char TEST_RGB[4 * 3 * 3] = {
    255, 0,   0,   0,   255, 0,   0,   0,   255, 255, 255, 255,
    0,   0,   0,   128, 128, 128, 255, 255, 0,   0,   255, 255,
    10,  20,  30,  40,  50,  60,  70,  80,  90,  200, 100, 50,
};

static void test_filters(void)
{
    /* Sub: each byte adds the pixel to its left. bpp 1, row 5 bytes. */
    unsigned char sub[5] = {10, 5, 5, 5, 5};
    CHECK(png_unfilter_row(1, sub, NULL, 5, 1) == 0, "sub accepted");
    CHECK(sub[0] == 10 && sub[1] == 15 && sub[2] == 20 && sub[3] == 25 && sub[4] == 30,
          "sub reconstructs running sum");

    /* Up: adds the row above. */
    const unsigned char prev[4] = {100, 101, 102, 103};
    unsigned char up[4] = {1, 2, 3, 4};
    CHECK(png_unfilter_row(2, up, prev, 4, 1) == 0, "up accepted");
    CHECK(up[0] == 101 && up[1] == 103 && up[2] == 105 && up[3] == 107,
          "up adds previous row");

    /* Average: left and above averaged, floor. */
    unsigned char avg[4] = {10, 10, 10, 10};
    CHECK(png_unfilter_row(3, avg, prev, 4, 1) == 0, "average accepted");
    /* i0: (0+100)/2 = 50 -> 60 ; i1: (60+101)/2 = 80 -> 90 ; i2: (90+102)/2 = 96 -> 106 ;
     * i3: (106+103)/2 = 104 -> 114 */
    CHECK(avg[0] == 60 && avg[1] == 90 && avg[2] == 106 && avg[3] == 114,
          "average predicts from left and above");

    /* Paeth: prediction is the neighbour closest to a+b-c, a wins ties.
     * i0: a=0,b=200,c=0 -> p=200, pb=0 wins -> 1+200 = 201
     * i1: a=201,b=200,c=200 -> p=201, pa=0 wins -> 1+201 = 202
     * (once the left neighbour tracks the row it wins, which is the behaviour
     * that makes Paeth cheap on photographic data) */
    unsigned char p[4] = {1, 1, 1, 1};
    const unsigned char pprev[4] = {200, 200, 200, 200};
    CHECK(png_unfilter_row(4, p, pprev, 4, 1) == 0, "paeth accepted");
    CHECK(p[0] == 201, "paeth first pixel predicts from above");
    CHECK(p[1] == 202 && p[2] == 203 && p[3] == 204,
          "paeth follows the reconstructed left neighbour");

    /* Unknown filter must be refused, not silently treated as None. */
    unsigned char bad[2] = {0, 0};
    CHECK(png_unfilter_row(9, bad, NULL, 2, 1) == -1, "unknown filter refused");
}

static void test_decode(void)
{
    png_image img;
    const int rc = png_decode_gray(TEST_PNG, sizeof(TEST_PNG), &img);
    CHECK(rc == PNG_OK, "embedded png decodes");
    if (rc != PNG_OK) {
        printf("  decode error: %s\n", png_error_name(rc));
        return;
    }
    CHECK(img.width == 4 && img.height == 3, "png dimensions 4x3");

    unsigned char want[4 * 3];
    image_rgb_to_gray(TEST_RGB, 4, 3, 0, want);
    int same = 1;
    for (int i = 0; i < 12; i++) {
        if (img.gray[i] != want[i]) {
            same = 0;
        }
    }
    CHECK(same, "rgb png matches the shared rgb->gray conversion");
    png_free(&img);
    CHECK(img.gray == NULL && img.width == 0, "png_free clears the image");

    /* Bad input is refused with a code, never a half image. */
    const unsigned char junk[16] = {0};
    CHECK(png_decode_gray(junk, sizeof(junk), &img) == PNG_ERR_SIGNATURE,
          "non-png rejected");
    CHECK(png_decode_gray(TEST_PNG, 20, &img) == PNG_ERR_TRUNCATED,
          "truncated png rejected");

    /* Container-level refusals (png_chunk.c): a corrupted IDAT payload must
     * fail its CRC rather than decode to noise, and a variant we do not handle
     * must say so instead of being half-decoded. */
    unsigned char corrupt[sizeof(TEST_PNG)];
    memcpy(corrupt, TEST_PNG, sizeof(TEST_PNG));
    corrupt[sizeof(TEST_PNG) - 20] ^= 0xFF; /* inside the IDAT payload */
    CHECK(png_decode_gray(corrupt, sizeof(corrupt), &img) == PNG_ERR_CRC,
          "corrupted idat is caught by crc");

    unsigned char deep[sizeof(TEST_PNG)];
    memcpy(deep, TEST_PNG, sizeof(TEST_PNG));
    deep[24] = 16; /* IHDR bit depth: 16-bit is out of scope */
    CHECK(png_decode_gray(deep, sizeof(deep), &img) == PNG_ERR_UNSUPPORTED,
          "16-bit png refused by code");

    unsigned char interlaced[sizeof(TEST_PNG)];
    memcpy(interlaced, TEST_PNG, sizeof(TEST_PNG));
    interlaced[28] = 1; /* IHDR interlace method */
    CHECK(png_decode_gray(interlaced, sizeof(interlaced), &img) == PNG_ERR_UNSUPPORTED,
          "interlaced png refused by code");

    /* IHDR compression (byte 26) and filter (byte 27) must be 0 in every legal
     * PNG; a file claiming otherwise is a variant we refuse rather than guess. */
    unsigned char comp[sizeof(TEST_PNG)];
    memcpy(comp, TEST_PNG, sizeof(TEST_PNG));
    comp[26] = 1;
    CHECK(png_decode_gray(comp, sizeof(comp), &img) == PNG_ERR_UNSUPPORTED,
          "non-zero compression method refused");

    unsigned char filt[sizeof(TEST_PNG)];
    memcpy(filt, TEST_PNG, sizeof(TEST_PNG));
    filt[27] = 1;
    CHECK(png_decode_gray(filt, sizeof(filt), &img) == PNG_ERR_UNSUPPORTED,
          "non-zero filter method refused");

    /* Colour type 3 (palette) needs a PLTE we do not parse. */
    unsigned char pal[sizeof(TEST_PNG)];
    memcpy(pal, TEST_PNG, sizeof(TEST_PNG));
    pal[25] = 3;
    CHECK(png_decode_gray(pal, sizeof(pal), &img) == PNG_ERR_UNSUPPORTED,
          "palette png refused by code");

    /* A PNG with no IDAT at all is truncated, not an empty image. */
    CHECK(png_decode_gray(TEST_PNG, 33, &img) == PNG_ERR_TRUNCATED,
          "png without idat rejected");
}

int main(void)
{
    test_filters();
    test_decode();
    return TEST_END("test_png");
}
