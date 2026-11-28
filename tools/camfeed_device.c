/* camfeed_device.c — the opaque capture handle: open, close, facts, grab.
 *
 * Device choice lives in camfeed_select.c, format negotiation in
 * camfeed_format.c; this file owns the lifetime and the frame extraction. Media
 * Foundation types never escape it.
 */

#include "camfeed_internal.h"

#include <stdio.h>
#include <stdlib.h>

/* Pixel format tags as the capture loop understands them. */
#define CAMFMT_RGB32 0
#define CAMFMT_NV12 1
#define CAMFMT_UNKNOWN 2

typedef struct {
    IMFSourceReader *reader;
} cam_dev;

void *camfeed_open_device(void)
{
    IMFActivate *chosen = camfeed_pick_device();
    if (chosen == NULL) {
        return NULL;
    }
    IMFMediaSource *src = NULL;
    IMFSourceReader *reader = NULL;
    HRESULT hr = IMFActivate_ActivateObject(chosen, &IID_IMFMediaSource, (void **)&src);
    camfeed_log("ActivateObject hr=0x%08lx src=%p", (unsigned long)hr, (void *)src);
    if (SUCCEEDED(hr)) {
        HRESULT hr2 = MFCreateSourceReaderFromMediaSource(src, NULL, &reader);
        camfeed_log("MFCreateSourceReader hr=0x%08lx reader=%p", (unsigned long)hr2,
                    (void *)reader);
        if (FAILED(hr2)) {
            reader = NULL;
        }
        IMFMediaSource_Release(src);
    }
    IMFActivate_Release(chosen);
    if (reader == NULL) {
        return NULL;
    }
    if (camfeed_apply_format(reader) != 0) {
        /* Keep going: stream_info() reports what actually stuck, and the
         * conversion path fails loudly if the format is unusable. */
        camfeed_log("no media type applied; relying on the default");
    }

    cam_dev *dev = calloc(1, sizeof(*dev));
    if (dev == NULL) {
        IMFSourceReader_Release(reader);
        return NULL;
    }
    dev->reader = reader;
    return dev;
}

void camfeed_close_device(void *handle)
{
    cam_dev *dev = (cam_dev *)handle;
    if (dev == NULL) {
        return;
    }
    if (dev->reader != NULL) {
        IMFSourceReader_Release(dev->reader);
    }
    free(dev);
}

/* Stream facts for the current media type: size, pixel format tag, stride. */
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

/* Grab one frame, converted to top-down BGRX32.
 *
 * Returns 1 with *out (malloc'd, caller frees) and the size, 0 when no frame is
 * available yet, -1 on end of stream, -2 on a hard error. The MF buffer is
 * unlocked and released before returning, so nothing MF-owned escapes. */
int camfeed_grab(void *handle, BYTE **out, int *ow, int *oh)
{
    cam_dev *dev = (cam_dev *)handle;
    if (dev == NULL || dev->reader == NULL || out == NULL) {
        return -2;
    }
    *out = NULL;

    DWORD flags = 0, stream = 0;
    LONGLONG ts = 0;
    IMFSample *sample = NULL;
    HRESULT hr = IMFSourceReader_ReadSample(
        dev->reader, (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &stream, &flags, &ts,
        &sample);
    if (FAILED(hr)) {
        camfeed_log("ReadSample failed hr=0x%08lx", (unsigned long)hr);
        return -2;
    }
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
        if (sample != NULL) {
            IMFSample_Release(sample);
        }
        return -1;
    }
    if (sample == NULL) {
        return 0;
    }

    int rc = 0;
    IMFMediaBuffer *buf = NULL;
    if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(sample, &buf))) {
        BYTE *data = NULL;
        DWORD maxlen = 0, curlen = 0;
        if (SUCCEEDED(IMFMediaBuffer_Lock(buf, &data, &maxlen, &curlen))) {
            unsigned w = 0, h = 0;
            int fmt = CAMFMT_UNKNOWN, stride = 0;
            if (camfeed_stream_info(handle, &w, &h, &fmt, &stride) == 0) {
                if (w == 0 || h == 0) {
                    w = 1280;
                    h = 960;
                }
                BYTE *dst = malloc((size_t)w * h * 4);
                if (dst != NULL) {
                    const size_t need = (size_t)w * h * 4;
                    if (fmt == CAMFMT_NV12 && curlen >= (size_t)w * h * 3 / 2) {
                        nv12_to_rgb32(data, curlen, (int)w, (int)h, stride, dst);
                        rc = 1;
                    } else if (fmt == CAMFMT_RGB32 && curlen >= need) {
                        rgb32_to_rgb32(data, (int)w, (int)h, stride, dst);
                        rc = 1;
                    } else {
                        camfeed_log("no usable conversion: fmt=%d curlen=%lu need=%zu stride=%d",
                                    fmt, (unsigned long)curlen, need, stride);
                    }
                    if (rc == 1) {
                        *out = dst;
                        *ow = (int)w;
                        *oh = (int)h;
                    } else {
                        free(dst);
                    }
                }
            }
            IMFMediaBuffer_Unlock(buf);
        }
        IMFMediaBuffer_Release(buf);
    }
    IMFSample_Release(sample);
    return rc;
}
