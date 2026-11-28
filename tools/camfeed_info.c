/* camfeed_info.c — stream facts: size, pixel format tag, stride.
 *
 * A separate TU from open/close/grab because it answers a different question:
 * grab is per-frame and hot, this runs once (or on format change) and its whole
 * job is to translate Media Foundation's attribute soup into the three integers
 * the capture loop actually uses.
 *
 * A missing attribute leaves the caller's value untouched, so "the device did
 * not tell us" is distinguishable from "the device said zero".
 */

#include "camfeed_internal.h"

int camfeed_stream_info(void *handle, unsigned *w, unsigned *h, int *fmt, int *stride)
{
    cam_dev *dev = (cam_dev *)handle;
    if (dev == NULL || dev->reader == NULL) {
        return -1;
    }
    IMFMediaType *cur = NULL;
    if (FAILED(IMFSourceReader_GetCurrentMediaType(
            dev->reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur))) {
        return -1;
    }
    UINT64 fs = 0;
    if (SUCCEEDED(IMFAttributes_GetUINT64((IMFAttributes *)cur, &MF_MT_FRAME_SIZE, &fs))) {
        *w = (UINT32)(fs >> 32);
        *h = (UINT32)(fs & 0xFFFFFFFFu);
    }
    GUID sub = {0};
    IMFAttributes_GetGUID((IMFAttributes *)cur, &MF_MT_SUBTYPE, &sub);
    if (IsEqualGUID(&sub, &MFVideoFormat_NV12)) {
        *fmt = CAMFMT_NV12;
    } else if (IsEqualGUID(&sub, &MFVideoFormat_RGB32) ||
               IsEqualGUID(&sub, &MFVideoFormat_ARGB32)) {
        *fmt = CAMFMT_RGB32;
    } else {
        *fmt = CAMFMT_UNKNOWN;
    }
    INT32 st = 0;
    if (SUCCEEDED(IMFAttributes_GetUINT32((IMFAttributes *)cur, &MF_MT_DEFAULT_STRIDE,
                                          (UINT32 *)&st))) {
        *stride = (int)st;
    }
    IMFMediaType_Release(cur);
    return 0;
}
