#ifndef FILE_READ_H
#define FILE_READ_H

/* file_read.h — read a whole file into memory, once, for the whole tree.
 *
 * Three modules had their own version of this loop (gallery's decoder, the app
 * registry loader, the PNG tool), each with its own ceiling and its own way of
 * reporting failure. One implementation keeps the failure text consistent and
 * means a fix (short read, size ceiling, NUL termination) lands everywhere.
 *
 * Caller frees *out with free(). The buffer is always NUL-terminated so text
 * callers can use it as a string; binary callers use *len.
 */

#include <stddef.h>
#include <stdint.h>

/* Returns 0 on success. On failure returns -1 and, when err is non-NULL, writes
 * a short reason. `max_bytes` is a ceiling: a bigger file is refused rather than
 * truncated, because a half-read registry or PNG decodes into nonsense. */
int file_read_all(const char *path, size_t max_bytes, uint8_t **out, size_t *len,
                  char *err, size_t errcap);

#endif /* FILE_READ_H */
