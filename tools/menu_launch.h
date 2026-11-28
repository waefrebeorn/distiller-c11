#ifndef MENU_LAUNCH_H
#define MENU_LAUNCH_H

/* menu_launch.h — run an app the way the panel needs it run: alone.
 *
 * The SPI panel and the SAM UART are single-owner resources, so the daemon must
 * let go of the panel before an app starts and take it back when the app exits.
 * This module only knows how to run a command with a working directory and a
 * deadline; the handover itself belongs to whoever owns the panel.
 */

#include <stddef.h>

/* Run `cmd` through /bin/sh in `cwd`. Returns the exit status (0..255), 128+signal
 * if it was killed, or -1 if it could not be started / timed out.
 * timeout_ms <= 0 means "no deadline". */
int menu_launch(const char *cmd, const char *cwd, int timeout_ms);

#endif /* MENU_LAUNCH_H */
