#ifndef DEGREE_DAYS_HISTORY_H
#define DEGREE_DAYS_HISTORY_H

#include "screens/weather_snapshot_history.h"

inline const char *parseDegreeDaysHistory(
    const char *json, SnapshotHistoryResult results[],
    ArduinoJson::Allocator *allocator = nullptr)
{
    if (!results)
        return "invalid degree day series";
    std::unique_ptr<SnapshotHistoryResult[]> parsed(
        new (std::nothrow) SnapshotHistoryResult[3]);
    if (!parsed)
        return "insufficient memory for degree days staging";
    SnapshotJsonReader reader(json);
    reader.skipWhitespace();
    if (reader.read() != '[')
        return "expected a degree days array";
    reader.skipWhitespace();
    size_t count = 0;
    int64_t last = 0;
    while (*reader.cursor != ']')
    {
        if (count)
        {
            if (reader.read() != ',')
                return "expected comma between degree day records";
            reader.skipWhitespace();
        }
        if (*reader.cursor != '{')
            return "expected a degree day object";
        JsonDocument document = allocator ? JsonDocument(allocator) : JsonDocument();
        const DeserializationError error = deserializeJson(document, reader);
        if (error)
            return error.c_str();
        const char *date = document["date"].as<const char *>();
        if (!date || std::strlen(date) != 10 || date[4] != '-' || date[7] != '-')
            return "invalid degree day date";
        char compact[9];
        std::snprintf(compact, sizeof(compact), "%.4s%.2s%.2s", date, date + 5, date + 8);
        int64_t timestamp;
        if (!parseSnapshotDate(compact, timestamp))
            return "invalid degree day date";
        if (count == SNAPSHOT_HISTORY_BUCKETS)
            return "too many degree day dates";
        if (count && timestamp <= last)
            return "degree day dates must be ordered and unique";
        const char *keys[] = {"HDD", "CDD", "Historic_HDD", "Historic_CDD"};
        double values[4];
        for (size_t i = 0; i < 4; ++i)
        {
            const JsonVariantConst value = document[keys[i]];
            if (!value.is<double>() || !std::isfinite(value.as<double>()) ||
                value.as<double>() < 0)
                return "degree day values must be finite nonnegative numbers";
            values[i] = value.as<double>();
        }
        if (values[0] > 0 && values[1] > 0)
            return "heating and cooling degree days cannot both be positive";
        const double historic = values[2] + values[3];
        if (!std::isfinite(historic))
            return "historic degree day total is too large";
        const double plotted[] = {values[0], values[1], historic};
        for (size_t i = 0; i < 3; ++i)
        {
            SnapshotHistoryResult &result = parsed[i];
            SnapshotHistoryBucket &bucket = result.buckets[count];
            bucket.startUtc = timestamp;
            bucket.latest = plotted[i];
            bucket.count = 1;
            if (!count)
                result.startUtc = timestamp;
            if (!result.sampleCount++)
                result.minimum = result.maximum = plotted[i];
            result.minimum = std::min(result.minimum, plotted[i]);
            result.maximum = std::max(result.maximum, plotted[i]);
        }
        last = timestamp;
        ++count;
        reader.skipWhitespace();
    }
    ++reader.cursor;
    reader.skipWhitespace();
    if (*reader.cursor)
        return "unexpected data after degree days array";
    for (size_t i = 0; i < 3; ++i)
    {
        parsed[i].endUtc = count ? last + 86400 : 0;
        parsed[i].bucketSeconds = 86400;
        parsed[i].aggregation = HistoryAggregation::Average;
        parsed[i].buckets.resize(count);
        results[i] = std::move(parsed[i]);
    }
    return nullptr;
}

#endif
