/* test_sam_lines.c — the SAM protocol, on a workstation.
 *
 * The UART needs a panel; the protocol does not. Framing and decode are pure, so
 * the cases that actually bite in the field are checked here in milliseconds
 * instead of by pressing buttons:
 *
 *   - a line split across reads (the common real case: 64-byte reads)
 *   - CRLF vs LF vs bare CR (one event, not two or three)
 *   - empty lines (ignored, never a button press of 0)
 *   - out-of-range digits ("300") treated as text, never as a button
 *   - an over-long line dropped whole, not truncated into a different button
 */

#include <stdio.h>
#include <string.h>

#include "sam_decode.h"
#include "sam_frame.h"

static int failures;
static int buttons[8];
static int button_count;
static int info_count;
static char last_info[512];

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("FAIL: %s\n", msg);                                         \
            failures++;                                                        \
        }                                                                      \
    } while (0)

static void on_line(void *user, const char *line)
{
    (void)user;
    uint8_t mask = 0;
    if (sam_decode_button(line, &mask)) {
        if (button_count < 8) {
            buttons[button_count] = mask;
        }
        button_count++;
        return;
    }
    info_count++;
    snprintf(last_info, sizeof(last_info), "%s", line);
}

static void reset(void)
{
    button_count = 0;
    info_count = 0;
    last_info[0] = '\0';
    memset(buttons, 0, sizeof(buttons));
}

static void feed(sam_framer *f, const char *s)
{
    (void)sam_framer_feed(f, s, strlen(s), on_line, NULL);
}

int main(void)
{
    sam_framer f;
    sam_framer_init(&f);

    /* one line, one button: 1 = UP, 4 = SELECT, 8 = SHUTDOWN */
    reset();
    feed(&f, "1\n");
    CHECK(button_count == 1 && buttons[0] == 1, "1 is UP");
    reset();
    feed(&f, "4\n");
    CHECK(button_count == 1 && buttons[0] == 4, "4 is SELECT");
    reset();
    feed(&f, "8\n");
    CHECK(button_count == 1 && buttons[0] == 8, "8 is SHUTDOWN");

    /* summed states and the extremes */
    reset();
    feed(&f, "3\n");
    CHECK(button_count == 1 && buttons[0] == 3, "3 is UP+DOWN");
    reset();
    feed(&f, "255\n");
    CHECK(button_count == 1 && buttons[0] == 255, "255 is all held");
    reset();
    feed(&f, "0\n");
    CHECK(button_count == 1 && buttons[0] == 0, "0 is released, still a state");

    /* CRLF must be one event; a bare CR likewise */
    reset();
    feed(&f, "2\r\n");
    CHECK(button_count == 1 && buttons[0] == 2, "CRLF emits one button");
    reset();
    feed(&f, "2\r");
    CHECK(button_count == 1 && buttons[0] == 2, "bare CR emits one button");
    reset();
    feed(&f, "\r\n\r\n");
    CHECK(button_count == 0 && info_count == 0, "empty lines emit nothing");

    /* a line split across reads is still one line */
    reset();
    feed(&f, "1");
    feed(&f, "");
    CHECK(button_count == 0, "partial line waits");
    feed(&f, "6\n");
    CHECK(button_count == 1 && buttons[0] == 16, "split line joins");

    /* out of range and non-numeric are informational */
    reset();
    feed(&f, "300\n");
    CHECK(button_count == 0 && info_count == 1, "300 is text, not a button");
    reset();
    feed(&f, "SAM v1.2 ready\n");
    CHECK(button_count == 0 && info_count == 1, "banner is text");
    CHECK(strcmp(last_info, "SAM v1.2 ready") == 0, "text arrives intact");

    /* sign and space are not v1 bitmasks */
    reset();
    feed(&f, "+4\n");
    CHECK(button_count == 0 && info_count == 1, "+4 is text");
    reset();
    feed(&f, " 4\n");
    CHECK(button_count == 0 && info_count == 1, "leading space is text");

    /* an over-long line is dropped whole, never truncated into a button */
    reset();
    {
        char big[SAM_LINE_MAX + 16];
        memset(big, '1', sizeof(big) - 1);
        big[sizeof(big) - 1] = '\0';
        (void)sam_framer_feed(&f, big, strlen(big), on_line, NULL);
        feed(&f, "\n");
    }
    CHECK(button_count == 0 && info_count == 0, "over-long line dropped, not pressed");
    CHECK(f.dropped == 1, "drop is counted");

    /* and the framer recovers for the next well-formed line */
    reset();
    feed(&f, "2\n");
    CHECK(button_count == 1 && buttons[0] == 2, "framer recovers after a drop");

    /* the decode itself, without any framing */
    {
        uint8_t m = 0;
        CHECK(sam_decode_button("8", &m) == 1 && m == 8, "decode 8");
        CHECK(sam_decode_button("9", &m) == 1 && m == 9, "decode 9 (8+1)");
        CHECK(sam_decode_button("256", &m) == 0, "decode 256 refused");
        CHECK(sam_decode_button("-1", &m) == 0, "decode -1 refused");
        CHECK(sam_decode_button("", &m) == 0, "decode empty refused");
        CHECK(sam_decode_button(NULL, &m) == 0, "decode null refused");
        CHECK(sam_decode_button("4x", &m) == 0, "decode trailing garbage refused");
    }

    if (failures == 0) {
        printf("test_sam_lines: ALL PASS\n");
        return 0;
    }
    printf("test_sam_lines: %d FAILURES\n", failures);
    return 1;
}
