#ifndef MENU_STATE_H
#define MENU_STATE_H

/* menu_state.h — the menu session: labels, selection, panel ownership.
 *
 * One owner per panel. menu_apply() renders the current selection with the C11
 * renderer and drives the panel on the partial waveform (~600 ms); menu_quality()
 * re-draws the same content on the 4G waveform (~6 s) when the screen has gone
 * idle and needs its contrast back.
 *
 * Thread-safe: every entry point takes the session lock, so an HTTP thread and
 * the idle-policy thread can both call it.
 */

#include <stddef.h>

typedef struct menu_state menu_state;

/* Open the panel and take a copy of the labels ('\0'-terminated array). */
menu_state *menu_open(const char *const *labels, size_t count, size_t selected);
void menu_close(menu_state *m);

/* Move the selection (dir != 0 -> next, dir < 0 -> previous, wrapping).
 * Returns the new index, or -1 on a dead session. */
int menu_move(menu_state *m, int dir);

/* Jump straight to `index` (clamped to the menu). Returns the selection set. */
size_t menu_select(menu_state *m, size_t index);

size_t menu_selected(const menu_state *m);
size_t menu_count(const menu_state *m);
const char *menu_label(const menu_state *m, size_t i);

/* Render + partial drive the current selection. 0 on success. */
int menu_apply(menu_state *m);

/* Render + 4G redraw the current selection (contrast/residue reset). */
int menu_quality(menu_state *m);

/* Tell the session which app each row launches. `scripts[i]` is a file name
 * (e.g. "app_gallery.py") or a shell fragment; NULL/"" means the row is not
 * launchable. `apps_dir` is the working directory, `python` the interpreter used
 * for *.py entries. */
void menu_set_apps(menu_state *m, const char *const *scripts, const char *apps_dir,
                   const char *cmd_prefix, const char *python, int timeout_ms);

/* Release the panel, run the selected app, take the panel back, repaint.
 * Returns the app's exit status, or -1 when the row has nothing to launch. */
int menu_launch_selected(menu_state *m);

/* 1 when the selected row has an app behind it. */
int menu_selected_launchable(const menu_state *m);

/* Re-read battery/link from sysfs. Returns 1 when a drawn value changed, so the
 * caller can repaint; 0 otherwise (including "no sysfs here"). */
int menu_refresh_status(menu_state *m);

/* 1 when a partial drive has happened since the last quality refresh, i.e. the
 * screen has residue waiting to be cleaned. Lets the idle policy fire ONCE per
 * quiet period instead of every poll. */
/* 1 when the selection changed and the glass is stale. Clears the flag, and
 * refuses (0, flag kept) while an app owns the panel. */
int menu_take_dirty(menu_state *m);

int menu_quality_due(const menu_state *m);

/* ms since the last user action (menu_move/menu_apply), for idle policy. */
long menu_idle_ms(const menu_state *m);

#endif /* MENU_STATE_H */
