#ifndef DRV_STREAM_REC_H
#define DRV_STREAM_REC_H

/* drv_stream_rec.h — the wire recorder used by the driver oracle.
 *
 * Records every (DC level, SPI byte) pair the driver emits, plus the delay
 * total, so a refactor of the driver TUs can be checked against the exact stream
 * the panel would have seen. Kept out of drv_stream.c so the script and the
 * recorder can be read — and changed — independently.
 */

#include <stddef.h>
#include <stdint.h>

#include "hw/einkdrv/einkdrv.h"

/* Start a fresh recording (also clears the delay total). */
void ds_rec_reset(void);

/* The ops table that captures instead of transmitting. Busy always reads ready,
 * so the script runs without hardware. */
void ds_rec_ops(einkdrv_ops *ops);

/* Bytes recorded so far; use as a mark between script steps. */
size_t ds_rec_count(void);

/* Total delay the driver asked for, in ms. */
long ds_rec_delays(void);

/* FNV-1a over the DC and SPI slices [from, to) of the recording. */
uint64_t ds_rec_hash(uint64_t h, size_t from, size_t to);

#endif /* DRV_STREAM_REC_H */
