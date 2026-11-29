#ifndef PRECIPITATION_HOURLY_FORECAST_H
#define PRECIPITATION_HOURLY_FORECAST_H

#include <ArduinoJson.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct HourlyPrecipitation
{
    uint8_t type;
    float probability;
};

struct HourlyPrecipitationDay
{
    char date[6];
    HourlyPrecipitation hours[24];
};

struct HourlyPrecipitationForecast
{
    HourlyPrecipitationDay days[3];
};

inline const char *parseHourlyPrecipitationForecast(
    const char *json, HourlyPrecipitationForecast &forecast)
{
    JsonDocument document;
    const DeserializationError error = deserializeJson(document, json);
    if (error)
        return error.c_str();
    if (!document.is<JsonArray>() || document.size() != 72)
        return "expected 72 hourly entries";

    HourlyPrecipitationForecast parsed = {};
    unsigned months[3] = {};
    unsigned dates[3] = {};
    uint32_t seen[3] = {};
    size_t dayCount = 0;
    for (JsonVariantConst entry : document.as<JsonArrayConst>())
    {
        const char *day = entry["day"].as<const char *>();
        unsigned month = 0, date = 0;
        int consumed = 0;
        if (!day || strlen(day) > 5 ||
            strspn(day, "0123456789") < 1 ||
            strspn(day, "0123456789") > 2 ||
            sscanf(day, "%u-%u%n", &month, &date, &consumed) != 2 ||
            day[consumed] != '\0' || month < 1 || month > 12)
            return "invalid day";
        const char *dayPart = strchr(day, '-');
        if (!dayPart || strlen(dayPart + 1) > 2 ||
            strspn(dayPart + 1, "0123456789") != strlen(dayPart + 1))
            return "invalid day";
        static const unsigned daysPerMonth[] =
            {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (date < 1 || date > daysPerMonth[month - 1])
            return "invalid day";

        size_t index = 0;
        while (index < dayCount && (months[index] != month || dates[index] != date))
            ++index;
        if (index == dayCount)
        {
            if (dayCount == 3)
                return "expected three days";
            months[index] = month;
            dates[index] = date;
            strcpy(parsed.days[index].date, day);
            ++dayCount;
        }

        const JsonVariantConst hour = entry["hour"];
        const JsonVariantConst type = entry["primary_precipitation_type"];
        const JsonVariantConst probability = entry["precipitation_probability"];
        if (!hour.is<int>() || hour.as<int>() < 0 || hour.as<int>() > 23 ||
            !type.is<int>() || type.as<int>() < 0 || type.as<int>() > 3 ||
            !probability.is<float>())
            return "invalid hourly precipitation";
        const float chance = probability.as<float>();
        if (!isfinite(chance) || chance < 0 || chance > 100)
            return "invalid precipitation probability";
        const int hourIndex = hour.as<int>();
        const uint32_t bit = 1UL << hourIndex;
        if (seen[index] & bit)
            return "duplicate hour";
        seen[index] |= bit;
        parsed.days[index].hours[hourIndex] = {
            static_cast<uint8_t>(type.as<int>()), chance};
    }
    if (dayCount != 3 || seen[0] != 0xffffff || seen[1] != 0xffffff ||
        seen[2] != 0xffffff)
        return "expected 24 hours per day";
    forecast = parsed;
    return nullptr;
}

#endif
