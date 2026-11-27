#ifndef _MOZA_TEST_UTIL_H
#define _MOZA_TEST_UTIL_H

#include <stdint.h>
#include <string.h>

/* Compare a frame against a hex string; spaces in `want` are ignored. */
static void assert_frame(const uint8_t* frame, int length, const char* want)
{
    char got[512];
    char expected[512];
    int j = 0;
    for (int i = 0; i < length; i++)
    {
        snprintf(got + 2 * i, 3, "%02x", frame[i]);
    }
    got[2 * (length > 0 ? length : 0)] = '\0';
    for (const char* p = want; *p != '\0'; p++)
    {
        if (*p != ' ')
        {
            expected[j++] = *p;
        }
    }
    expected[j] = '\0';
    assert_string_equal(got, expected);
}

#endif
