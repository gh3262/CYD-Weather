#ifndef HUMIDITY_PAGE_VALUES_H
#define HUMIDITY_PAGE_VALUES_H

#include "screens/weather_page_values.h"

using HumidityPageValues = WeatherPageValues<18>;

inline const char *parseHumidityPageValues(const char *json,
                                           HumidityPageValues &values)
{
    HumidityPageValues parsed;
    const char *error = parseWeatherPageValues(json, parsed, 3, 7);
    if (error)
        return error;

    for (size_t i = 0; i < parsed.size(); i += 3)
    {
        const double humidity = std::strtod(parsed[i].data(), nullptr);
        if (humidity < 0 || humidity > 100)
            return "humidity must be between 0 and 100";
    }

    values = parsed;
    return nullptr;
}

#endif
