#ifndef IO_NETPBM_H
#define IO_NETPBM_H

/* io/netpbm.h — the two netpbm dumps everything in this tree used to hand-roll.
 *
 * Three files wrote the same headers with their own fopen/fwrite/error handling:
 * the gallery's --save, dump_frame's -o PGM and png_info's -o PGM. One writer each,
 * so the "P4 is 1 bit MSB-first, P5 is 8 bit" detail lives in exactly one place and
 * a new tool cannot get the header wrong.
 *
 * Both return 0 on success, -1 with a reason in err.
 */

#include <stddef.h>
#include <stdint.h>

/* 8-bit greyscale, "P5 w h 255" + w*h samples. */
int netpbm_write_pgm(const char *path, const uint8_t *gray, size_t w, size_t h,
                     char *err, size_t errlen);

/* 1-bit, "P4 w h" + rows packed MSB-first, exactly the panel's own layout. */
int netpbm_write_pbm(const char *path, const uint8_t *packed, size_t w, size_t h,
                     char *err, size_t errlen);

#endif /* IO_NETPBM_H */
