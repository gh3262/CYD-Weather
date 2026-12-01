#ifndef DEGREE_DAYS_SUMMARY_VALUES_H
#define DEGREE_DAYS_SUMMARY_VALUES_H

#include <ArduinoJson.h>
#include <array>
#include <math.h>

using DegreeDaysSummaryValues = std::array<float, 12>;

inline const char *parseDegreeDaysSummaryValues(const char *json,
                                                DegreeDaysSummaryValues &values)
{
    static const char *const keys[] = {
        "hdd_today", "cdd_today", "historic_hdd_today", "historic_cdd_today",
        "hdd_mtd", "cdd_mtd", "historic_hdd_mtd", "historic_cdd_mtd",
        "hdd_30d", "cdd_30d", "historic_hdd_30d", "historic_cdd_30d",
    };
    JsonDocument document;
    const DeserializationError error = deserializeJson(document, json);
    if (error)
        return error.c_str();
    if (!document.is<JsonObject>())
        return "expected an object";

    DegreeDaysSummaryValues parsed;
    for (size_t i = 0; i < parsed.size(); ++i)
    {
        const JsonVariantConst value = document[keys[i]];
        if (!value.is<float>())
            return "expected all twelve numeric degree-day values";
        parsed[i] = value.as<float>();
        if (!isfinite(parsed[i]))
            return "degree-day value is not finite";
    }
    values = parsed;
    return nullptr;
}

#endif
