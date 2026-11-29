#ifndef MENU_LAUNCH_CMD_H
#define MENU_LAUNCH_CMD_H

/* menu_launch_cmd.h — registry entry to command line, with no side effects.
 *
 * The registry stores bare file names ("app_gallery.py") that live in the SDK's
 * examples directory, and v1 runs them through its venv interpreter. The rules are
 * small but were tangled into the launch sequence, so they could only be tested by
 * actually launching something:
 *
 *   contains '/'      used as given (a path is already a path)
 *   cmd_prefix set    prefix + script        ("examples/")
 *   otherwise         "./" + script          (sh does not search ".")
 *   ends in .py       python + " " + that    when an interpreter is configured
 *
 * Returns 0, or -1 when there is nothing to run or the buffer is too small.
 */

#include <stddef.h>

int menu_launch_cmd_build(char *out, size_t cap, const char *script,
                          const char *cmd_prefix, const char *python);

#endif /* MENU_LAUNCH_CMD_H */
