/* camfeed_format.c — which pixel format we ask the device for.
 *
 * RGB32 first because the conversion to top-down BGRX32 is then a stride copy.
 * MF refuses RGB32 at some resolutions (2592x1944 returns E_INVALIDMEDIATYPE),
 * so the fallback asks for the device's own native type and the conversion path
 * in camfeed_pix.c takes over (NV12 -> RGB32 for the onn camera).
 */

#include "camfeed_internal.h"

int camfeed_apply_format(IMFSourceReader *reader)
{
    if (reader == NULL) {
        return -1;
    }
    IMFMediaType *mt = NULL;
    if (FAILED(MFCreateMediaType(&mt))) {
        return -1;
    }
    IMFMediaType_SetGUID(mt, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    IMFMediaType_SetGUID(mt, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32);
    HRESULT hr = IMFSourceReader_SetCurrentMediaType(
        reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, mt);
    camfeed_log("SetCurrentMediaType(RGB32) hr=0x%08lx", (unsigned long)hr);
    IMFMediaType_Release(mt);
    if (SUCCEEDED(hr)) {
        return 0;
    }

    IMFMediaType *native = NULL;
    HRESULT hrn = IMFSourceReader_GetNativeMediaType(
        reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &native);
    camfeed_log("GetNativeMediaType hr=0x%08lx", (unsigned long)hrn);
    if (FAILED(hrn) || native == NULL) {
        return -1;
    }
    HRESULT hrs = IMFSourceReader_SetCurrentMediaType(
        reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, native);
    camfeed_log("SetCurrentMediaType(native) hr=0x%08lx", (unsigned long)hrs);
    IMFMediaType_Release(native);
    return SUCCEEDED(hrs) ? 0 : -1;
}
