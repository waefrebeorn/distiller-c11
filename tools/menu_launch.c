/* menu_launch.c — fork/exec with a working directory and a deadline.
 *
 * /bin/sh -c is deliberate: apps.json names plain files ("app_gallery.py") and
 * the v1 launches them through the venv interpreter, so the command line is
 * allowed to be a shell fragment. Nothing here interpolates untrusted input
 * beyond the recorded app name, which comes from the registry the device owns.
 *
 * The child is put in its own session so Ctrl-C on the daemon does not kill a
 * running app mid-refresh, and so the app can own the terminal devices it opens.
 */

#define _POSIX_C_SOURCE 200809L

#include "menu_launch.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* sync() lives in unistd.h but glibc hides it behind _DEFAULT_SOURCE. */
extern void sync(void);

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

int menu_launch(const char *cmd, const char *cwd, int timeout_ms)
{
    if (cmd == NULL || cmd[0] == '\0') {
        return -1;
    }
    /* v1 does os.sync() before handing the hardware to an app: the child may
     * open the same SPI/UART devices, so no buffered write may land after it
     * starts. */
    sync();
    pid_t pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        setsid();
        if (cwd != NULL && cwd[0] != '\0' && chdir(cwd) != 0) {
            _exit(127);
        }
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    const long t0 = now_ms();
    for (;;) {
        int st = 0;
        pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == pid) {
            if (WIFEXITED(st)) {
                return WEXITSTATUS(st);
            }
            if (WIFSIGNALED(st)) {
                return 128 + WTERMSIG(st);
            }
            return -1;
        }
        if (r < 0) {
            return -1;
        }
        if (timeout_ms > 0 && now_ms() - t0 > timeout_ms) {
            kill(pid, SIGTERM);
            struct timespec grace = {.tv_sec = 1, .tv_nsec = 0};
            nanosleep(&grace, NULL);
            kill(pid, SIGKILL);
            waitpid(pid, &st, 0);
            return -1;
        }
        struct timespec tick = {.tv_sec = 0, .tv_nsec = 50 * 1000000L};
        nanosleep(&tick, NULL);
    }
}
