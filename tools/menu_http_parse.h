#ifndef MENU_HTTP_PARSE_H
#define MENU_HTTP_PARSE_H

/* menu_http_parse.h — request-line parsing, with no socket in it.
 *
 * Private to the menu_http TUs. The socket work (recv, send, close) stays in
 * menu_http_conn.c; the question "what did the client ask for" is pure string
 * work, so it lives here and is tested on a workstation. That matters more than
 * it sounds: the routes are addressed by position ("/app/" is 5 bytes, then
 * digits), and an off-by-one there answers the wrong app or 400s a legal request.
 */

#include <stddef.h>

/* Path out of a request head, in place: "GET /btn/up HTTP/1.1\r\n..." -> the
 * bytes "/btn/up" (the terminating space becomes NUL). Returns NULL when the
 * head is not a request line. */
char *menu_http_request_path(char *head);

/* Index from "/app/<digits>". Returns 0 and writes *index on success, -1 when
 * the path is not an app route or the number is missing/too long. */
int menu_http_app_index(const char *path, unsigned *index);

/* Button name from "/btn/<name>", stopping at '?', '/' or end. Returns the
 * length written (0 when there is no name), and always NUL-terminates. */
size_t menu_http_button_name(const char *path, char *out, size_t cap);

#endif /* MENU_HTTP_PARSE_H */
