#ifndef MENU_BUTTONS_H
#define MENU_BUTTONS_H

/* menu_buttons.h — the physical buttons as an input source for the daemon.
 *
 * Thin adapter over src/hw/sam (the v1 UART protocol module): it opens the SAM
 * serial device, lets that module do the line/CRC parsing, and reports one
 * SAM_BTN_* bit per press so the daemon can share one state machine between the
 * hardware buttons and the web dashboard.
 *
 * The SAM device is exclusive in practice — two readers split the byte stream
 * and both see garbage — so start this only when the old menu process is gone.
 */

#include <stdint.h>

/* Called with a single sam_button bit (1 up, 2 down, 4 select, 8 shutdown). */
typedef void (*menu_key_fn)(void *ud, int key);

/* Returns 0 on success, -1 if the device cannot be opened. */
int menu_buttons_start(const char *dev, uint32_t baud, menu_key_fn fn, void *ud);
void menu_buttons_stop(void);

#endif /* MENU_BUTTONS_H */
