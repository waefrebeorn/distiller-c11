/* test_gallery.c — the viewer's host-testable half.
 *
 * Three things can go wrong in the gallery that no camera can tell you:
 *   1. option parsing (a flag silently ignored looks like "the app ignores me")
 *   2. directory order (positions drive the UP/DOWN navigation, so an unstable
 *      listing loses the user's place between runs)
 *   3. the frame the panel is handed (size, and which side is ink)
 *
 * Panel and buttons are not covered here by design: gallery_session.c is the
 * only file that touches them and it needs the device's GPIO/SPI.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h> /* mkdir(path) with one argument */
#else
#include <sys/stat.h>
#endif
#include <unistd.h>

#include "apps/gallery/gallery_options.h"
#include "apps/gallery/gallery_scan.h"
#include "apps/gallery/gallery_view.h"

static int failures;

/* mkdir differs by platform: one argument on Windows, two on POSIX. */
static void make_dir(const char *path)
{
#ifdef _WIN32
    (void)mkdir(path);
#else
    (void)mkdir(path, 0777);
#endif
}

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

/* 4x3 RGB PNG, the same bytes test_png decodes: left column black, right
 * column white, middle column grey. */
static const unsigned char TEST_PNG[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00,
    0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04,
    0x00, 0x00, 0x00, 0x03, 0x08, 0x02, 0x00, 0x00, 0x00, 0x3B,
    0x96, 0x39, 0x91, 0x00, 0x00, 0x00, 0x25, 0x49, 0x44, 0x41,
    0x54, 0x78, 0xDA, 0x63, 0xF8, 0xCF, 0xC0, 0xC0, 0x00, 0xC6,
    0x40, 0x00, 0xA4, 0x18, 0x1A, 0x1A, 0x1A, 0x40, 0x0C, 0x20,
    0xE6, 0x12, 0x91, 0xD3, 0x30, 0xB2, 0x71, 0x0B, 0x88, 0x3A,
    0x91, 0x62, 0x04, 0x00, 0x29, 0xC4, 0x0E, 0x97, 0xCF, 0xE6,
    0xF8, 0x57, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44,
    0xAE, 0x42, 0x60, 0x82,
};

static void test_options(void)
{
    gallery_opts o;
    gallery_opts_default(&o);
    CHECK(strcmp(o.dir, "./assets") == 0, "default dir");
    CHECK(o.buttons_dev != NULL, "buttons default on");
    CHECK(o.shot == -1, "default is interactive");
    CHECK(o.wave == GALLERY_WAVE_FAST, "default waveform is the fast one");
    CHECK(o.no_panel == 0, "default does not skip the panel");

    char *argv[] = {"gallery", "--dir", "/tmp/x", "--shot", "3", "--no-buttons",
                    "--no-panel", "--save", "out.pbm", "--wave-4g", NULL};
    CHECK(gallery_opts_parse(&o, 10, argv) == 0, "flags parse");
    CHECK(strcmp(o.dir, "/tmp/x") == 0, "--dir honoured");
    CHECK(o.shot == 3, "--shot honoured");
    CHECK(o.buttons_dev == NULL, "--no-buttons honoured");
    CHECK(o.no_panel == 1, "--no-panel honoured");
    CHECK(o.save_path != NULL && strcmp(o.save_path, "out.pbm") == 0, "--save honoured");
    CHECK(o.wave == GALLERY_WAVE_4G, "--wave-4g honoured");

    char *bad[] = {"gallery", "--nope", NULL};
    CHECK(gallery_opts_parse(&o, 2, bad) == -1, "unknown option rejected");

    char *boot[] = {"gallery", "--wave-boot", NULL};
    CHECK(gallery_opts_parse(&o, 2, boot) == 0 && o.wave == GALLERY_WAVE_BOOT,
          "--wave-boot honoured");
}

/* Build a scratch tree: two PNGs, a jpg and a dotfile. Expect exactly the two
 * PNGs, sorted, with no dotfile. */
static void test_scan(void)
{
    const char *dir = "gallery_scan_test";
    make_dir("gallery_scan_test"); /* EEXIST is fine */
    FILE *f;
    if ((f = fopen("gallery_scan_test/b_second.png", "wb")) != NULL) {
        fwrite(TEST_PNG, 1, sizeof(TEST_PNG), f);
        fclose(f);
    }
    if ((f = fopen("gallery_scan_test/a_first.PNG", "wb")) != NULL) {
        fwrite(TEST_PNG, 1, sizeof(TEST_PNG), f);
        fclose(f);
    }
    if ((f = fopen("gallery_scan_test/notes.txt", "wb")) != NULL) {
        fputs("ignore me", f);
        fclose(f);
    }
    if ((f = fopen("gallery_scan_test/.hidden.png", "wb")) != NULL) {
        fwrite(TEST_PNG, 1, sizeof(TEST_PNG), f);
        fclose(f);
    }

    gallery_list list;
    CHECK(gallery_scan(dir, &list) == 0, "scan of a real directory succeeds");
    CHECK(list.count == 2, "only .png files are listed (case-insensitive)");
    if (list.count == 2) {
        CHECK(strcmp(gallery_basename(list.paths[0]), "a_first.PNG") == 0,
              "sorted by name: uppercase extension still first");
        CHECK(strcmp(gallery_basename(list.paths[1]), "b_second.png") == 0,
              "sorted by name: second entry");
    }
    CHECK(gallery_scan("gallery_scan_no_such_dir", &list) == -1,
          "missing directory reports failure");
    (void)unlink("gallery_scan_test/a_first.PNG");
    (void)unlink("gallery_scan_test/b_second.png");
    (void)unlink("gallery_scan_test/notes.txt");
    (void)unlink("gallery_scan_test/.hidden.png");
    (void)rmdir("gallery_scan_test");
}

/* Two 1x1 PNGs with known content: the only way to test geometry without
 * guessing what a fixture image contains. A solid black 1x1 must pack to all
 * 0x00 (0 bits = ink), a solid white one to all 0xFF (1 bits = paper) at any
 * panel size, because contain-fit scales it to the whole short axis and the
 * letterbox is white. */
static const unsigned char PNG_1X1_BLACK[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x00, 0x00, 0x00, 0x00, 0x3A, 0x7E, 0x9B, 0x55, 0x00, 0x00, 0x00,
    0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0x60, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x01, 0xE5, 0x27, 0xDE, 0xFC, 0x00, 0x00, 0x00, 0x00, 0x49,
    0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};

static const unsigned char PNG_1X1_WHITE[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
    0x08, 0x00, 0x00, 0x00, 0x00, 0x3A, 0x7E, 0x9B, 0x55, 0x00, 0x00, 0x00,
    0x0A, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0xF8, 0x0F, 0x00, 0x01,
    0x01, 0x01, 0x00, 0x1C, 0xB0, 0x8C, 0x99, 0x00, 0x00, 0x00, 0x00, 0x49,
    0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};

static int write_file_bytes(const char *path, const unsigned char *data, size_t len)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    const size_t put = fwrite(data, 1, len, f);
    fclose(f);
    return (put == len) ? 0 : -1;
}

static void test_render(void)
{
    const size_t w = 16, h = 16, bytes = w * h / 8;
    unsigned char frame[32];
    unsigned char again[32];
    char err[128] = {0};

    /* solid black 1x1 -> every bit 0 */
    CHECK(write_file_bytes("gallery_black.png", PNG_1X1_BLACK,
                           sizeof(PNG_1X1_BLACK)) == 0,
          "scratch black png written");
    CHECK(gallery_render("gallery_black.png", w, h, frame, bytes,
                         err, sizeof(err)) == 0,
          "render of a black png succeeds");
    int ones = 0;
    for (size_t i = 0; i < bytes; i++) {
        ones += __builtin_popcount(frame[i]);
    }
    CHECK(ones == 0, "solid black packs to zero set bits (0 = ink)");

    /* solid white 1x1 -> every bit 1 */
    CHECK(write_file_bytes("gallery_white.png", PNG_1X1_WHITE,
                           sizeof(PNG_1X1_WHITE)) == 0,
          "scratch white png written");
    CHECK(gallery_render("gallery_white.png", w, h, frame, bytes,
                         err, sizeof(err)) == 0,
          "render of a white png succeeds");
    ones = 0;
    for (size_t i = 0; i < bytes; i++) {
        ones += __builtin_popcount(frame[i]);
    }
    CHECK(ones == (int)(bytes * 8), "solid white packs to all ones (1 = paper)");

    /* a real fixture must render identically twice (no uninitialised canvas) */
    CHECK(write_file_bytes("gallery_mixed.png", TEST_PNG, sizeof(TEST_PNG)) == 0,
          "scratch fixture written");
    CHECK(gallery_render("gallery_mixed.png", w, h, frame, bytes,
                         err, sizeof(err)) == 0,
          "render of the fixture succeeds");
    CHECK(gallery_render("gallery_mixed.png", w, h, again, bytes,
                         err, sizeof(err)) == 0 &&
              memcmp(frame, again, bytes) == 0,
          "two renders of one file are byte-identical");

    CHECK(gallery_render("gallery_render_missing.png", w, h, frame, bytes,
                         err, sizeof(err)) == -1,
          "missing file reports failure");
    CHECK(err[0] != 0, "failure carries a reason");

    /* a frame buffer shorter than the pack needs must fail, not overflow */
    CHECK(gallery_render("gallery_mixed.png", w, h, frame, bytes - 1,
                         err, sizeof(err)) == -1,
          "short frame buffer is refused");

    (void)unlink("gallery_black.png");
    (void)unlink("gallery_white.png");
    (void)unlink("gallery_mixed.png");
}

int main(void)
{
    test_options();
    test_scan();
    test_render();
    if (failures == 0) {
        printf("test_gallery: ALL PASS\n");
        return 0;
    }
    printf("test_gallery: %d FAILURES\n", failures);
    return 1;
}
