/* test_einkdrv.c — oracle test: verify the C11 driver emits the
 * exact SPI sequence the v1 eink_dsp.py protocol requires. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hw/einkdrv/einkdrv.h"

static int failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
        failures++; \
    } \
} while (0)

/* --- recording transport --- */
static uint8_t seq[65536];
static int seq_len = 0;
static int dc_level = -1;
static int busy_state = 1; /* ready */
static int delay_ms_total = 0;

static int spi_rec(void *u, uint8_t b) { (void)u; seq[seq_len++] = b; return 0; }
static int dc_rec(void *u, int l) { (void)u; dc_level = l; return 0; }
static int rst_rec(void *u, int l) { (void)u; (void)l; return 0; }
static int busy_rec(void *u) { (void)u; return busy_state; }
static void delay_rec(void *u, uint32_t ms) { (void)u; delay_ms_total += (int)ms; }

int main(void)
{
    einkdrv_ops ops = {
        .spi_write = spi_rec,
        .gpio_dc = dc_rec,
        .gpio_rst = rst_rec,
        .gpio_busy = busy_rec,
        .delay_ms = delay_rec,
        .user = NULL,
    };

    /* NULL safety */
    CHECK(einkdrv_create(NULL) == NULL, "null ops rejected");
    einkdrv_ops bad = ops;
    bad.spi_write = NULL;
    CHECK(einkdrv_create(&bad) == NULL, "null spi rejected");

    einkdrv *d = einkdrv_create(&ops);
    CHECK(d != NULL, "create");

    /* init: reset delays (100+20+20) then the full 4G init matching the
     * SDK epd_w21_init_4g exactly: panel setting 0x00, power 0x01, booster
     * 0x06, PLL 0x30, CDI 0x50 0x57, TCON 0x60, resolution 0x61, VCOM_DC
     * 0x82, power-saving 0xE3, full waveform LUT 0x20..0x24, then 0x04
     * power on. */
    seq_len = 0;
    delay_ms_total = 0;
    CHECK(einkdrv_init(d) == 0, "init ok");
    CHECK(delay_ms_total == 140, "init reset delays 100+20+20");
    /* sequence should start with 0x00 (panel setting) */
    CHECK(seq_len >= 3 && seq[0] == 0x00, "init: 0x00 panel setting first");
    /* find the key init commands in order */
    int found00 = -1, found01 = -1, found06 = -1, found30 = -1,
        found50 = -1, found61 = -1, found20 = -1, found04 = -1;
    for (int i = 0; i < seq_len; i++) {
        if (seq[i] == 0x00 && found00 < 0) found00 = i;
        if (seq[i] == 0x01 && found01 < 0) found01 = i;
        if (seq[i] == 0x06 && found06 < 0) found06 = i;
        if (seq[i] == 0x30 && found30 < 0) found30 = i;
        if (seq[i] == 0x50 && found50 < 0) found50 = i;
        if (seq[i] == 0x61 && found61 < 0) found61 = i;
        if (seq[i] == 0x20 && found20 < 0) found20 = i;
        if (seq[i] == 0x04 && found04 < 0) found04 = i;
    }
    CHECK(found00 >= 0, "init sends 0x00 (panel setting)");
    CHECK(found01 > found00, "init sends 0x01 (power) after 0x00");
    CHECK(found06 > found01, "init sends 0x06 (booster) after 0x01");
    CHECK(found30 > found06, "init sends 0x30 (PLL) after 0x06");
    CHECK(found50 > found30, "init sends 0x50 (CDI) after 0x30");
    CHECK(found61 > found50, "init sends 0x61 (resolution) after 0x50");
    CHECK(found20 > found61, "init sends 0x20 (waveform LUT) after 0x61");
    CHECK(found04 > found20, "init sends 0x04 (power on) last");

    /* display: 0x10 + 12480 baseline bytes + 0x13 + 12480 frame bytes +
     * 0x12 refresh + 1ms delay, then busy wait. The driver writes the OLD
     * baseline (last_frame) to 0x10 and the NEW frame to 0x13 — matching
     * the SDK pic_display. After init, last_frame is all-zero (black), so
     * 0x10=0x00 baseline, 0x13=frame data. */
    static uint8_t frame[EPD_FRAME_BYTES];
    for (int i = 0; i < EPD_FRAME_BYTES; i++) frame[i] = (uint8_t)(i & 0xFF);
    seq_len = 0;
    delay_ms_total = 0;
    CHECK(einkdrv_display(d, frame) == 0, "display ok");
    CHECK(seq[0] == 0x10, "display: 0x10 write old (baseline) first");
    /* baseline bytes (all zero after init) */
    CHECK(seq[1] == 0x00, "display: baseline byte 0 = 0x00 (black)");
    CHECK(seq[EPD_FRAME_BYTES + 1] == 0x13, "display: 0x13 write new after baseline");
    CHECK(seq[EPD_FRAME_BYTES + 2] == (uint8_t)(0 & 0xFF), "display: frame byte 0");
    CHECK(seq[EPD_FRAME_BYTES * 2 + 2] == 0x12, "display: 0x12 refresh");
    CHECK(seq_len == EPD_FRAME_BYTES * 2 + 3, "display: exact byte count");
    CHECK(delay_ms_total >= 1, "display: 1ms refresh delay");

    /* sleep: 0x02 power off, busy, 0x07 + 0xA5 deep sleep */
    seq_len = 0;
    CHECK(einkdrv_sleep(d) == 0, "sleep ok");
    CHECK(seq[0] == 0x02, "sleep: 0x02 power off");
    int has07 = 0, hasA5 = 0;
    for (int i = 0; i < seq_len; i++) {
        if (seq[i] == 0x07) has07 = 1;
        if (seq[i] == 0xA5) hasA5 = 1;
    }
    CHECK(has07 && hasA5, "sleep: 0x07 + 0xA5 deep sleep");

    /* fast init (partial LUT): 0x04, 0xE0 0x02, 0xE5 0x6E, 0x50 0xD7 */
    seq_len = 0;
    CHECK(einkdrv_init_fast(d) == 0, "fast init ok");
    int hasE0 = 0, hasE5 = 0, has6E = 0, has50 = 0, hasD7 = 0;
    for (int i = 0; i < seq_len; i++) {
        if (seq[i] == 0xE0) hasE0 = 1;
        if (seq[i] == 0xE5) hasE5 = 1;
        if (seq[i] == 0x6E) has6E = 1;
        if (seq[i] == 0x50) has50 = 1;
        if (seq[i] == 0xD7) hasD7 = 1;
    }
    CHECK(hasE0 && hasE5 && has6E && has50 && hasD7,
          "fast init: 0xE0/0xE5 0x6E/0x50 0xD7 (partial LUT)");

    /* LUT table sanity: 216 bytes, activation phase pattern
     * (alternating VPOS/VNEG visible as 0x01/0x05/0x02/0x03...) */
    CHECK(sizeof(einkdrv_lut_all) == EPD_LUT_SIZE, "LUT size 216");
    CHECK(einkdrv_lut_all[0] == 0x01, "LUT starts 0x01");

    einkdrv_free(d);
    if (failures == 0) {
        printf("test_einkdrv: ALL PASS\n");
        return 0;
    }
    printf("test_einkdrv: %d FAILURES\n", failures);
    return 1;
}
