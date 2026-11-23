/* Xbox platform adapters for cryptographic entropy and UTC certificate checks. */
#if defined(MBEDTLS_CONFIG_FILE)
#include MBEDTLS_CONFIG_FILE
#else
#include "mbedtls/config.h"
#endif
#include <xtl.h>
#include <winsockx.h>
#include <string.h>
#include "mbedtls/entropy.h"
#include "mbedtls/platform_util.h"

#if defined(MBEDTLS_ENTROPY_HARDWARE_ALT)
int mbedtls_hardware_poll(void *data, unsigned char *output,
                         size_t len, size_t *olen)
{
    (void)data;
    *olen = 0;
    if(len > 0x7fffffff || XNetRandom(output, (UINT)len) != 0)
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    *olen = len;
    return 0;
}
#endif

#if defined(MBEDTLS_HAVE_TIME_DATE) && defined(MBEDTLS_PLATFORM_GMTIME_R_ALT)
struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *tt, struct tm *out)
{
    ULARGE_INTEGER ticks;
    FILETIME filetime;
    SYSTEMTIME utc;
    static const int days[] = {0,31,59,90,120,151,181,212,243,273,304,334};
    if(!tt || !out || *tt < 0 || (ULONGLONG)*tt > 253402300799ULL) return NULL;
    ticks.QuadPart = (ULONGLONG)*tt * 10000000ULL + 116444736000000000ULL;
    filetime.dwLowDateTime = ticks.LowPart;
    filetime.dwHighDateTime = ticks.HighPart;
    if(!FileTimeToSystemTime(&filetime, &utc)) return NULL;
    memset(out, 0, sizeof(*out));
    out->tm_year = utc.wYear - 1900;
    out->tm_mon = utc.wMonth - 1;
    out->tm_mday = utc.wDay;
    out->tm_hour = utc.wHour;
    out->tm_min = utc.wMinute;
    out->tm_sec = utc.wSecond;
    out->tm_wday = utc.wDayOfWeek;
    out->tm_yday = days[out->tm_mon] + utc.wDay - 1;
    if(utc.wMonth > 2 && utc.wYear % 4 == 0 &&
       (utc.wYear % 100 != 0 || utc.wYear % 400 == 0)) ++out->tm_yday;
    return out;
}
#endif
