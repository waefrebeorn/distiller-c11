/* camfeed_device.c — Media Foundation device bring-up, behind an opaque handle.
 *
 * Media Foundation types never leave this file: callers hold a void* and ask
 * for stream facts through camfeed_stream_info(). That keeps the capture loop
 * free of MF headers and makes "which device did we pick" testable in one
 * place.
 *
 * Device choice: friendly-name substring (default "onn"), else the first
 * enumerated device. Format: ask for RGB32, fall back to the native type when
 * MF refuses (it does at 2592x1944 — MF_E_INVALIDMEDIATYPE).
 */

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include "camfeed_rig.h"

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Pixel format tags as the capture loop understands them. */
#define CAMFMT_RGB32 0
#define CAMFMT_NV12 1
#define CAMFMT_UNKNOWN 2

typedef struct {
    IMFSourceReader *reader;
} cam_dev;

static int keep_device(IMFActivate *act)
{
    LPWSTR name = NULL;
    UINT32 len = 0;
    if (FAILED(IMFActivate_GetAllocatedString(act, &MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME,
                                              &name, &len))) {
        return 0;
    }
    char narrow[256] = {0};
    WideCharToMultiByte(CP_UTF8, 0, name, -1, narrow, sizeof(narrow) - 1, NULL, NULL);
    CoTaskMemFree(name);
    CharLowerA(narrow);
    char want[128];
    snprintf(want, sizeof(want), "%s", g_device);
    CharLowerA(want);
    return strstr(narrow, want) != NULL;
}

void *camfeed_open_device(void)
{
    IMFAttributes *attr = NULL;
    if (FAILED(MFCreateAttributes(&attr, 1))) {
        return NULL;
    }
    IMFAttributes_SetGUID(attr, &MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                          &MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
    IMFActivate **devs = NULL;
    UINT32 count = 0;
    HRESULT hr = MFEnumDeviceSources(attr, &devs, &count);
    camfeed_log("MFEnumDeviceSources hr=0x%08lx count=%u", (unsigned long)hr,
                (unsigned)count);
    if (FAILED(hr) || count == 0) {
        IMFAttributes_Release(attr);
        return NULL;
    }
    IMFActivate *chosen = NULL;
    for (UINT32 i = 0; i < count; i++) {
        if (chosen == NULL && keep_device(devs[i])) {
            chosen = devs[i];
            IMFActivate_AddRef(chosen);
        }
    }
    if (chosen == NULL) {
        chosen = devs[0];
        IMFActivate_AddRef(chosen);
    }
    for (UINT32 i = 0; i < count; i++) {
        IMFActivate_Release(devs[i]);
    }
    CoTaskMemFree(devs);
    IMFAttributes_Release(attr);

    IMFMediaSource *src = NULL;
    IMFSourceReader *reader = NULL;
    HRESULT hr2 = IMFActivate_ActivateObject(chosen, &IID_IMFMediaSource, (void **)&src);
    camfeed_log("ActivateObject hr=0x%08lx src=%p", (unsigned long)hr2, (void *)src);
    if (SUCCEEDED(hr2)) {
        HRESULT hr3 = MFCreateSourceReaderFromMediaSource(src, NULL, &reader);
        camfeed_log("MFCreateSourceReader hr=0x%08lx reader=%p", (unsigned long)hr3,
                    (void *)reader);
        if (FAILED(hr3)) {
            reader = NULL;
        }
        IMFMediaSource_Release(src);
    }
    IMFActivate_Release(chosen);
    if (reader == NULL) {
        return NULL;
    }

    IMFMediaType *mt = NULL;
    MFCreateMediaType(&mt);
    IMFMediaType_SetGUID(mt, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    IMFMediaType_SetGUID(mt, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32);
    HRESULT hr4 = IMFSourceReader_SetCurrentMediaType(
        reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, mt);
    camfeed_log("SetCurrentMediaType(RGB32) hr=0x%08lx", (unsigned long)hr4);
    IMFMediaType_Release(mt);
    if (FAILED(hr4)) {
        IMFMediaType *native = NULL;
        HRESULT hr5 = IMFSourceReader_GetNativeMediaType(
            reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native);
        camfeed_log("GetNativeMediaType hr=0x%08lx", (unsigned long)hr5);
        if (SUCCEEDED(hr5) && native != NULL) {
            HRESULT hr6 = IMFSourceReader_SetCurrentMediaType(
                reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, native);
            camfeed_log("SetCurrentMediaType(native) hr=0x%08lx", (unsigned long)hr6);
            IMFMediaType_Release(native);
        }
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
