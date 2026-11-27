#include <stddef.h>
#include <string.h>

#include "wheel_model_info.h"

static const int cs_v21_button_map[] = { 0, 1, 3, 6, 8, 9 };

/* Same order as AZOM's KnownModels: a longer prefix must precede its stem. */
static const MozaWheelModelInfo known_models[] =
{
    { "GS V2P",               "GS V2 Pro",            10, 10, NULL,              false },
    { "GS",                   "GS V2 Pro",            10, 10, NULL,              false },
    { "CS V2.1",              "CS V2",                10, 6,  cs_v21_button_map, false },
    { "W17",                  "CS Pro",               16, 8,  NULL,              false },
    { "W18",                  "KS Pro",               18, 10, NULL,              false },
    { "W20",                  "Ford Mustang GTD",     16, 12, NULL,              false },
    { "KS",                   "KS",                   10, 10, NULL,              false },
    { "W11",                  "Lamborghini Revuelto", 0,  16, NULL,              false },
    { "W05",                  "Porsche Mission R",    0,  4,  NULL,              false },
    { "W06",                  "ESSENZA SCV12",        10, 0,  NULL,              false },
    { "W13",                  "FSR V2",               16, 10, NULL,              false },
    { "FSR",                  "FSR V1",               10, 10, NULL,              false },
    { "VGS",                  "Vision GS",            10, 8,  NULL,              false },
    { "TSW",                  "TSW",                  10, 14, NULL,              false },
    { "RS V2",                "RS V2",                10, 10, NULL,              false },
    { "RS D-Shape Alcantara", "RS Alcantara D-Shape", 10, 10, NULL,              false },
    { "RS D-Shape Leather",   "RS Leather D-Shape",   10, 10, NULL,              false },
    { "RS Alcantara",         "RS Alcantara Round",   10, 10, NULL,              false },
    { "RS Leather",           "RS Leather Round",     10, 10, NULL,              false },
    { "CS",                   "CS",                   10, 0,  NULL,              true  },
};

const MozaWheelModelInfo* moza_wheel_model_lookup(const char* model_name)
{
    if (model_name == NULL)
    {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(known_models) / sizeof(known_models[0]); i++)
    {
        const char* prefix = known_models[i].prefix;
        if (strncmp(model_name, prefix, strlen(prefix)) == 0)
        {
            return &known_models[i];
        }
    }
    return NULL;
}

uint32_t moza_wheel_rpm_window_mask(const MozaWheelModelInfo* info)
{
    if (info == NULL || info->rpm_led_count <= 0)
    {
        return 0;
    }
    if (info->rpm_led_count >= 32)
    {
        return 0xFFFFFFFFu;
    }
    return (1u << info->rpm_led_count) - 1;
}

uint32_t moza_wheel_button_window_mask(const MozaWheelModelInfo* info)
{
    if (info == NULL || info->button_led_map == NULL)
    {
        return 0;
    }
    uint32_t mask = 0;
    for (int i = 0; i < info->button_led_count; i++)
    {
        mask |= 1u << info->button_led_map[i];
    }
    return mask;
}

int moza_wheel_button_led_index(const MozaWheelModelInfo* info, int n)
{
    if (info != NULL && info->button_led_map != NULL && n >= 0 && n < info->button_led_count)
    {
        return info->button_led_map[n];
    }
    return n;
}
