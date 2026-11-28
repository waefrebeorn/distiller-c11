/* camfeed_select.c — which physical camera we attach to.
 *
 * Separate from the capture code because "did it pick the right device" is the
 * question that wastes the most time when a rig stops producing frames: the
 * answer is here, and every step of it is logged.
 */

#include "camfeed_internal.h"

#include <stdio.h>
#include <string.h>

static int name_matches(IMFActivate *act)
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

IMFActivate *camfeed_pick_device(void)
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
        if (chosen == NULL && name_matches(devs[i])) {
            chosen = devs[i];
            IMFActivate_AddRef(chosen);
        }
    }
    if (chosen == NULL) {
        chosen = devs[0]; /* nothing matched: take what enumeration gave us */
        IMFActivate_AddRef(chosen);
    }
    for (UINT32 i = 0; i < count; i++) {
        IMFActivate_Release(devs[i]);
    }
    CoTaskMemFree(devs);
    IMFAttributes_Release(attr);
    return chosen;
}
