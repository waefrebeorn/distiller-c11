/* menu_launch_cmd.c — the registry-to-command rules, and nothing else. */

#include "menu_launch_cmd.h"

#include <stdio.h>
#include <string.h>

int menu_launch_cmd_build(char *out, size_t cap, const char *script,
                          const char *cmd_prefix, const char *python)
{
    if (out == NULL || cap == 0 || script == NULL || script[0] == '\0') {
        return -1;
    }
    const int is_py = (strstr(script, ".py") != NULL);
    const int has_slash = (strchr(script, '/') != NULL);

    char rel[256];
    int n;
    if (has_slash) {
        n = snprintf(rel, sizeof(rel), "%s", script);
    } else if (cmd_prefix != NULL && cmd_prefix[0] != '\0') {
        n = snprintf(rel, sizeof(rel), "%s%s", cmd_prefix, script);
    } else {
        n = snprintf(rel, sizeof(rel), "./%s", script);
    }
    if (n < 0 || (size_t)n >= sizeof(rel)) {
        return -1;
    }

    if (is_py && python != NULL && python[0] != '\0') {
        n = snprintf(out, cap, "%s %s", python, rel);
    } else {
        n = snprintf(out, cap, "%s", rel);
    }
    return (n < 0 || (size_t)n >= cap) ? -1 : 0;
}
