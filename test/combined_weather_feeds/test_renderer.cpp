#include "app.h"
#include <HTTPClient.h>
#include "screens/snapshot_history_page.h"
#include "widgets/line_chart_widget.h"
#include "screens/clouds_history.h"
#include "screens/precipitation_daily_history.h"
#include "screens/degree_days_history.h"
#include "screens/hourly_forecast.h"
#include "screens/barometer_trend_history.h"
#include "clouds_fixture.h"
#include "temperature_daily_fixture.h"
#include "temperature_hourly_fixture.h"
#include "humidity_hourly_fixture.h"
#include "wind_daily_fixture.h"

#include <cstdlib>
#include <new>

TestSerial Serial;
TestWiFi WiFi;
uint32_t testMillis = 1000;
std::deque<TestHttpResponse> testResponses;
std::vector<std::string> testUrls;
std::function<void()> testOnGet;
AdafruitIOManager adafruitIOManager;
static TestGraphics graphics;
TestGraphics *gfx = &graphics;
static bool failAllocation = false;
static size_t draws = 0;
static size_t checks = 0;
static size_t trendDraws = 0;
static bool pressureForecastTest = false;
static double pressureForecastDivider = NAN;
static size_t cloudDraws = 0;
static double cloudDivider = NAN;
static size_t dailyForecastDraws = 0;
static double dailyDivider = NAN;
static size_t windDailyDraws = 0;
static double windDailyDivider = NAN;
static size_t precipitationDraws = 0;
static double precipitationDivider = NAN;
static size_t hourlyTemperatureDraws = 0;
static double hourlyTemperatureCutoff = NAN;
static size_t hourlyHumidityDraws = 0;
static size_t degreeDaysDraws = 0;
static double hourlyHumidityCutoff = NAN;

static void setTestTimezone(const char *zone)
{
#ifdef _WIN32
    _putenv_s("TZ", zone);
    _tzset();
#else
    setenv("TZ", zone, 1);
    tzset();
#endif
}

void *operator new[](size_t size, const std::nothrow_t &) noexcept
{
    if (failAllocation)
    {
        failAllocation = false;
        return nullptr;
    }
    try { return ::operator new[](size); }
    catch (const std::bad_alloc &) { return nullptr; }
}

static void check(bool condition, const char *message)
{
    ++checks;
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

void clearScreen(uint16_t) { graphics.printed.clear(); }
void titleBar(const char *) {}
void setDefaultFont() {}
void centerText(const char *text, int, uint16_t, int) { graphics.printed.emplace_back(text); }
void drawNav1(const char *) {}
void drawNav4(const char *) {}

bool drawPrecipitationChartWidget(const LineChartWidgetOptions &chart,
                                  const LineChartPoint *rain, const LineChartPoint *showers,
                                  const LineChartPoint *hours, size_t count, double width)
{
    ++precipitationDraws;
    int64_t today = 0;
    check(completedHistoryEndUtc(static_cast<int64_t>(time(nullptr)), today) &&
          chart.pastForecastX == static_cast<double>(today),
          "precipitation divider follows local midnight");
    precipitationDivider = chart.pastForecastX;
    check(count == 2 && width == 86400 * 0.75 &&
          chart.minimumY == 0 && chart.maximumY == 24 &&
          chart.forecastBarInterval == 86400 &&
          rain[0].y == 6 && showers[0].y == 9 && hours[0].y == 12 &&
          std::isnan(rain[1].y) && std::isnan(showers[1].y) && hours[1].y == 1,
          "renderer supplies proportional rain, showers and unknown wet hours");
    return true;
}

LineChartWidgetOptions::LineChartWidgetOptions()
    : pastForecastX(NAN), forecastBarInterval(0.0), referenceLineY(NAN),
      referenceLineColor(CYD_RED), futureLineStartX(NAN), futureLineColor(CYD_YELLOW),
      rangeBarsStartAtX(false), lineWidth(1) {}
bool drawLineChartSeriesWidget(const LineChartWidgetOptions &chart,
                               const LineChartSeries *series, size_t count)
{
    if (chart.referenceLineY == 32)
    {
        ++draws;
        check(count == 1 && chart.referenceLineColor == CYD_RED &&
              chart.minimumY == 22 && chart.maximumY == 75 &&
              series[0].points[0].y == 60 && series[0].points[1].y == 65,
              "hourly temperature expands scale to include red freezing reference");
        return true;
    }
    if (!std::isnan(chart.pastForecastX))
    {
        ++windDailyDraws;
        int64_t today = 0;
        check(completedHistoryEndUtc(static_cast<int64_t>(time(nullptr)), today) &&
              chart.pastForecastX == static_cast<double>(today),
              "daily wind divider follows the local calendar date");
        windDailyDivider = chart.pastForecastX;
        check(count == 2 && series[0].pointCount == 28 && series[1].pointCount == 28 &&
              series[0].color == CYD_CYAN && series[1].color == CYD_YELLOW &&
              chart.maximumX - chart.minimumX == 28 * 86400 &&
              chart.minimumY == 0 && std::fabs(chart.maximumY - 36.67) < 0.00001,
              "daily wind draws cyan speed and yellow gust lines on the zero-based mph scale");
        for (size_t i = 0; i < 28; ++i)
            check(series[0].points[i].x == chart.minimumX + i * 86400 + 43200 &&
                  series[1].points[i].x == series[0].points[i].x &&
                  std::fabs(series[0].points[i].y - DAILY_WIND_SPEED[i]) < 0.00001 &&
                  std::fabs(series[1].points[i].y - DAILY_WIND_GUST[i]) < 0.00001,
                  "daily wind renderer preserves both values and every date");
        return true;
    }
    ++draws;
    check(count == 2 && series[0].pointCount == 2 && series[1].pointCount == 2,
          "both snapshot lines retain exactly the supplied points");
    check(series[0].points[0].y == 4 && series[0].points[1].y == 5 &&
          std::isnan(series[1].points[0].y) && series[1].points[1].y == 8,
          "renderer preserves values and leading null without aggregation");
    return true;
}
bool drawBarChartWidget(const LineChartWidgetOptions &, const LineChartPoint *, size_t,
                        double, int) { ++draws; return true; }
bool drawFloatingBarChartWidget(const LineChartWidgetOptions &chart, const LineChartPoint *lows,
                                const LineChartPoint *highs, size_t count, double width)
{
    ++draws;
    if (!std::isnan(chart.pastForecastX))
    {
        ++dailyForecastDraws;
        int64_t today = 0;
        check(completedHistoryEndUtc(static_cast<int64_t>(time(nullptr)), today) &&
              chart.pastForecastX == static_cast<double>(today),
              "temperature divider uses the start of today's local date");
        dailyDivider = chart.pastForecastX;
        check(count == 28 && chart.maximumX - chart.minimumX == 28 * 86400 &&
              width == 86400 * 0.75 && chart.lineColor == CYD_CYAN &&
              chart.referenceLineY == 32 && chart.referenceLineColor == CYD_RED &&
              chart.forecastBarInterval == 86400 &&
              std::fabs(chart.minimumY - 22.0) < 0.00001 &&
              std::fabs(chart.maximumY - 91.73) < 0.00001,
              "daily forecast retains cyan 75-percent floating bars and temperature Y scale");
        for (size_t i = 0; i < count; ++i)
            check(lows[i].x == chart.minimumX + i * 86400 + 43200 &&
                  highs[i].x == lows[i].x &&
                  std::fabs(lows[i].y - DAILY_TEMPERATURE_MIN[i]) < 0.00001 &&
                  std::fabs(highs[i].y - DAILY_TEMPERATURE_MAX[i]) < 0.00001,
                  "daily forecast renderer preserves every supplied date and temperature endpoint");
        return true;
    }
    check(count == 30 && chart.maximumX - chart.minimumX == 30 * 86400 &&
          width == 86400 * 0.75, "daily chart renders all 30 dates at 75 percent slot width");
    for (size_t i = 0; i < count; ++i)
        check(lows[i].x == chart.minimumX + i * 86400 + 43200 &&
              highs[i].x == lows[i].x && lows[i].y == static_cast<double>(i) - 5 &&
              highs[i].y == static_cast<double>(i) + 10,
              "daily floating bars preserve exact dates and low/high values including zero");
    return true;
}
static HistoryChartScale scale(double, double) { return {1, 5}; }
static HistoryChartScale humidityScale(double, double) { return {10, 20}; }

bool drawTwoBarLineChartWidget(const LineChartWidgetOptions &chart,
                               const LineChartPoint *heating, const LineChartPoint *cooling,
                               const LineChartPoint *historic, size_t count,
                               double width, uint16_t coolingColor, uint16_t lineColor)
{
    ++degreeDaysDraws;
    int64_t today = 0;
    check(completedHistoryEndUtc(static_cast<int64_t>(time(nullptr)), today) &&
          chart.pastForecastX == static_cast<double>(today) &&
          count == 2 && chart.minimumY == 0 && chart.maximumY == 21 &&
          chart.lineColor == CYD_RED && coolingColor == 0x001f && lineColor == CYD_WHITE &&
          width == 86400 * 0.75 && heating[0].y == 20 && cooling[1].y == 2 &&
          historic[0].y == 11 && historic[1].y == 7 &&
          heating[0].x == historic[0].x && cooling[1].x == historic[1].x,
          "degree days renderer supplies red and blue bars and historic line with dates");
    return true;
}

bool drawBarLineChartWidget(const LineChartWidgetOptions &chart,
                            const LineChartPoint *sunshine,
                            const LineChartPoint *cloudCover, size_t count,
                            double width, uint16_t lineColor)
{
    ++cloudDraws;
    int64_t today = 0;
    check(completedHistoryEndUtc(static_cast<int64_t>(time(nullptr)), today) &&
          chart.pastForecastX == static_cast<double>(today),
          "cloud divider uses local calendar midnight encoded on the date-only axis");
    cloudDivider = chart.pastForecastX;
    check(count == 28 && chart.maximumX - chart.minimumX == 28 * 86400 &&
          chart.minimumY == 0 && chart.maximumY == 100 && width == 86400 * 0.75 &&
          chart.lineColor == CYD_YELLOW && lineColor == CYD_CYAN &&
          chart.lineWidth == 3 &&
          chart.forecastBarInterval == 0,
          "Clouds uses yellow bars and a three-pixel cyan line on a fixed 0-100 scale");
    for (size_t i = 0; i < count; ++i)
        check(sunshine[i].x == chart.minimumX + i * 86400 + 43200 &&
              cloudCover[i].x == sunshine[i].x &&
              std::fabs(cloudCover[i].y - CLOUDS_MEAN[i]) < 0.00001 &&
              std::fabs(sunshine[i].y - CLOUDS_SUNSHINE[i]) < 0.00001,
              "cloud renderer preserves supplied sunshine and mean cover values and centers");
    return true;
}

bool drawPressureTrendChartWidget(const LineChartWidgetOptions &chart,
                                  const LineChartPoint *lows,
                                  const LineChartPoint *highs,
                                  const LineChartPoint *averages, size_t count, double width)
{
    ++trendDraws;
    if (pressureForecastTest)
    {
        const time_t now = time(nullptr);
        struct tm local;
        check(localtime_r(&now, &local) != nullptr, "local forecast time available");
        local.tm_hour -= local.tm_hour % 3;
        local.tm_min = local.tm_sec = 0;
        local.tm_isdst = -1;
        check(chart.pastForecastX == static_cast<double>(std::mktime(&local)),
              "pressure forecast divider marks the current local bucket start");
        pressureForecastDivider = chart.pastForecastX;
    }
    else
        check(std::isnan(chart.pastForecastX), "historical trend has no forecast divider");
    check(count == 25 && width == 10800 * 0.75 &&
          chart.maximumX - chart.minimumX == 25 * 10800,
          "trend renders all 25 supplied three-hour slots");
    for (size_t i = 0; i < count; ++i)
        check(lows[i].x == chart.minimumX + i * 10800 + 5400 &&
              highs[i].x == lows[i].x && averages[i].x == lows[i].x &&
              lows[i].y == 1018.0 + i * 0.1 &&
              highs[i].y == 1020.0 + i * 0.1 &&
              averages[i].y == 1018.25 + i * 0.1,
              "trend renderer preserves min/max/average and bucket centers");
    return true;
}

bool drawFloatingBarLineChartWidget(const LineChartWidgetOptions &chart,
                                    const LineChartPoint *lower,
                                    const LineChartPoint *upper,
                                    const LineChartPoint *line, size_t count,
                                    double width, uint16_t color)
{
    if (chart.referenceLineY == 32)
    {
        ++hourlyTemperatureDraws;
        int64_t hour = 0;
        check(currentTemperatureForecastHour(static_cast<int64_t>(time(nullptr)), hour) &&
              chart.futureLineStartX == static_cast<double>(hour),
              "hourly color cutoff follows the current local hour");
        hourlyTemperatureCutoff = chart.futureLineStartX;
        check(count == 24 && width == 3600 && chart.maximumX - chart.minimumX == 86400 &&
              chart.rangeBarsStartAtX && chart.lineColor == CYD_LIGHT_GRAY &&
              chart.lineWidth == 3 && color == CYD_MAGENTA &&
              chart.futureLineColor == CYD_YELLOW &&
              chart.referenceLineY == 32 && chart.referenceLineColor == CYD_RED &&
              std::isnan(chart.pastForecastX) &&
              std::fabs(chart.minimumY - 20.71) < 1e-5 &&
              std::fabs(chart.maximumY - 83.1) < 1e-5,
              "hourly chart uses gray statistical band, magenta/yellow line and freezing reference");
        for (size_t i = 0; i < count; ++i)
            check(lower[i].x == chart.minimumX + i * 3600 && upper[i].x == lower[i].x &&
                  line[i].x == lower[i].x &&
                  std::fabs(lower[i].y - HOURLY_LOWER_BOUNDS[i]) < 1e-5 &&
                  std::fabs(upper[i].y - HOURLY_UPPER_BOUNDS[i]) < 1e-5 &&
                  std::fabs(line[i].y - HOURLY_TEMPERATURES[i]) < 1e-5,
                  "hourly temperature renderer preserves supplied values");
        return true;
    }

    ++hourlyHumidityDraws;
    int64_t hour = 0;
    check(currentLocalForecastHour(static_cast<int64_t>(time(nullptr)), hour) &&
          chart.futureLineStartX == static_cast<double>(hour),
          "hourly humidity color cutoff follows the current local hour");
    hourlyHumidityCutoff = chart.futureLineStartX;
    check(count == 3 && width == 3600 && chart.maximumX - chart.minimumX == 86400 &&
          chart.rangeBarsStartAtX && chart.lineColor == CYD_LIGHT_GRAY &&
          chart.lineWidth == 3 && color == CYD_MAGENTA &&
          chart.futureLineColor == CYD_GREEN &&
          std::isnan(chart.referenceLineY) && std::isnan(chart.pastForecastX) &&
          chart.yTickInterval == 10 && chart.yLabelInterval == 20 &&
          std::fabs(chart.minimumY - 58) < 1e-5 &&
          std::fabs(chart.maximumY - 94) < 1e-5,
          "hourly humidity uses a gray 1 SD band and magenta/green lines without freezing reference");
    check(lower[0].y == 68 && upper[0].y == 80 && line[0].y == 74 &&
          std::isnan(line[1].y) && lower[2].y == 69 && upper[2].y == 83 &&
          line[2].y == 76,
          "hourly humidity renderer preserves bounds, values and null gaps");
    return true;
}

int main()
{
    static const HistoryChartSeries degreeSeries[] = {
        {"pages.om-hdd", HistoryAggregation::Average, CYD_RED, "HDD"},
        {"pages.om-hdd", HistoryAggregation::Average, 0x001f, "CDD"},
        {"pages.om-hdd", HistoryAggregation::Average, CYD_WHITE, "Historic avg"},
    };
    const HistoryChartPage degreePage = {
        "Degree Days", degreeSeries, 3, 28 * 86400, 86400, "28 days", "",
        0, 1, true, scale, HistoryChartStyle::DegreeDays,
    };
    static SnapshotHistoryResult degreeHistory[3];
    check(!parseDegreeDaysHistory(
        "[{\"date\":\"2026-11-30\",\"HDD\":20,\"CDD\":0,\"Historic_HDD\":10,\"Historic_CDD\":1},"
        "{\"date\":\"2026-12-01\",\"HDD\":0,\"CDD\":2,\"Historic_HDD\":7,\"Historic_CDD\":0}]",
        degreeHistory), "parse degree days renderer fixture");
    NumericHistoryStatus degreeStatus;
    degreeStatus.state = NumericHistoryState::Ready;
    degreeStatus.hasData = true;
    degreeStatus.revision = 1;
    drawHistoryChartFrame(degreePage);
    refreshHistoryChartData(degreePage, degreeHistory, degreeStatus, false);
    check(degreeDaysDraws == 1, "degree days chart renders");

    static const HistoryChartSeries series[] = {
        {"pages.wind-line", HistoryAggregation::Average, CYD_CYAN, "Speed"},
        {"pages.wind-line", HistoryAggregation::Maximum, CYD_YELLOW, "Gust"},
    };
    const HistoryChartPage page = {
        "Last 72 Hours", series, 2, 72 * 3600, 3600, "72 hours", " mph",
        0, 2, true, scale, HistoryChartStyle::Line,
    };
    const SnapshotHistoryField fields[] = {
        {"speed", HistoryAggregation::Average}, {"gust", HistoryAggregation::Maximum},
    };
    static SnapshotHistoryResult histories[2];
    check(!parseWeatherSnapshotHistory(
        "[{\"ts\":\"2026110500\",\"speed\":4,\"gust\":null},"
        "{\"ts\":\"2026110501\",\"speed\":5,\"gust\":8}]", fields, 2, false, histories),
        "decode renderer fixture");
    NumericHistoryStatus status;
    status.state = NumericHistoryState::Ready;
    status.hasData = true;
    status.revision = 1;
    drawHistoryChartFrame(page);
    failAllocation = true;
    refreshHistoryChartData(page, histories, status, false);
    check(draws == 0 &&
          graphics.printed.back() == "Not enough memory for chart",
          "chart allocation failure is visible and does not abort");
    refreshHistoryChartData(page, histories, status, false);
    check(draws == 1, "same revision can redraw after memory becomes available");
    refreshHistoryChartData(page, histories, status, false);
    check(draws == 1, "unchanged chart is not redrawn");
    refreshHistoryChartData(page, histories, status, true);
    check(draws == 2 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "Stale") != graphics.printed.end(),
          "stale retained data still redraws after renderer refactor");
    NumericHistoryResult rawHistories[2];
    for (size_t s = 0; s < 2; ++s)
    {
        rawHistories[s].startUtc = histories[s].startUtc;
        rawHistories[s].endUtc = histories[s].endUtc;
        rawHistories[s].aggregation = series[s].aggregation;
        rawHistories[s].sampleCount = histories[s].sampleCount;
        rawHistories[s].minimum = histories[s].minimum;
        rawHistories[s].maximum = histories[s].maximum;
        rawHistories[s].buckets.resize(2);
        for (size_t i = 0; i < 2; ++i)
        {
            NumericHistoryBucket &bucket = rawHistories[s].buckets[i];
            bucket.startUtc = histories[s].buckets[i].startUtc;
            bucket.count = histories[s].buckets[i].count;
            bucket.sum = bucket.minimum = bucket.maximum = bucket.latest =
                histories[s].buckets[i].latest;
        }
    }
    ++status.revision;
    refreshHistoryChartData(page, rawHistories, status, false);
    check(draws == 3, "legacy numeric histories still render with unchanged point values");
    static const HistoryChartSeries temperatureSeries[] = {
        {"pages.temp-line", HistoryAggregation::Average, CYD_CYAN, nullptr},
    };
    const HistoryChartPage temperaturePage = {
        "Last 72 Hours", temperatureSeries, 1, 72 * 3600, 3600, "72 hours", " F",
        1, 10, false, scale, HistoryChartStyle::Line,
    };
    const SnapshotHistoryField temperatureFields[] = {
        {"ftemp", HistoryAggregation::Average},
    };
    static SnapshotHistoryResult temperatureHistory;
    check(!parseWeatherSnapshotHistory(
        "[{\"ts\":\"2026110500\",\"ftemp\":60},{\"ts\":\"2026110501\",\"ftemp\":65}]",
        temperatureFields, 1, false, &temperatureHistory),
        "parse warm hourly temperature fixture");
    drawHistoryChartFrame(temperaturePage);
    ++status.revision;
    refreshHistoryChartData(temperaturePage, &temperatureHistory, status, false, 32);
    check(draws == 4, "hourly chart renders the freezing reference");
    static const HistoryChartSeries dailySeries[] = {
        {"pages.om-temp", HistoryAggregation::Minimum, CYD_CYAN, "Low"},
        {"pages.om-temp", HistoryAggregation::Maximum, CYD_CYAN, "High"},
    };
    const HistoryChartPage dailyPage = {
        "Daily Temps - 30 Days", dailySeries, 2, 30 * 86400, 86400, "30 days", " F",
        1, 10, false, scale, HistoryChartStyle::DailyFloatingBars,
    };
    for (size_t s = 0; s < 2; ++s)
    {
        histories[s].startUtc = 1791244800;
        histories[s].endUtc = histories[s].startUtc + 30 * 86400;
        histories[s].bucketSeconds = 86400;
        histories[s].aggregation = dailySeries[s].aggregation;
        histories[s].sampleCount = 30;
        histories[s].buckets.resize(30);
        for (size_t i = 0; i < 30; ++i)
        {
            auto &bucket = histories[s].buckets[i];
            bucket.startUtc = histories[s].startUtc + i * 86400;
            bucket.count = 1;
            bucket.latest = static_cast<double>(i) + (s ? 10 : -5);
        }
        histories[s].minimum = histories[s].buckets.front().latest;
        histories[s].maximum = histories[s].buckets.back().latest;
    }
    drawHistoryChartFrame(dailyPage);
    ++status.revision;
    refreshHistoryChartData(dailyPage, histories, status, false);
    check(draws == 5 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "30/30 days") !=
              graphics.printed.end(),
          "30 paired daily bars render with a 30/30 footer");
    const HistoryChartPage forecastPage = {
        "Daily Temps - 28 Days", dailySeries, 2, 28 * 86400, 86400, "28 days", " F",
        1, 10, false, scale, HistoryChartStyle::DailyForecastFloatingBars,
    };
    check(!parseDailyForecastHistory(DAILY_TEMPERATURE_SNAPSHOT, DAILY_TEMPERATURE_FIELDS,
                                    2, histories), "parse daily forecast renderer fixture");
    setTestTimezone("UTC12");
    drawHistoryChartFrame(forecastPage);
    ++status.revision;
    failAllocation = true;
    refreshHistoryChartData(forecastPage, histories, status, false, 32);
    check(dailyForecastDraws == 0 && graphics.printed.back() == "Not enough memory for chart",
          "daily forecast allocation failure is visible");
    refreshHistoryChartData(forecastPage, histories, status, false, 32);
    check(dailyForecastDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "28/28 days") !=
              graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "10/28") !=
              graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "11/24") !=
              graphics.printed.end(),
          "daily forecast retries and labels the actual date window and paired-day count");
    refreshHistoryChartData(forecastPage, histories, status, false, 32);
    check(dailyForecastDraws == 1, "unchanged daily forecast is not redrawn");
    refreshHistoryChartData(forecastPage, histories, status, true, 32);
    check(dailyForecastDraws == 2, "stale daily forecast redraws retained bars");
    const double previousDailyDivider = dailyDivider;
    setTestTimezone("UTC-12");
    refreshHistoryChartData(forecastPage, histories, status, true, 32);
    check(dailyForecastDraws == 3 && dailyDivider == previousDailyDivider + 86400,
          "daily divider follows local midnight without a new feed revision");
    refreshHistoryChartData(forecastPage, histories, status, true, 32);
    check(dailyForecastDraws == 3, "new daily divider date is cached");
    check(!parseDailyForecastHistory("[]", DAILY_TEMPERATURE_FIELDS, 2, histories),
          "parse empty daily forecast");
    ++status.revision;
    refreshHistoryChartData(forecastPage, histories, status, false, 32);
    check(dailyForecastDraws == 3 && graphics.printed.back() == "No paired daily readings",
          "empty daily forecast shows no fabricated bars");
    static const HistoryChartSeries windDailySeries[] = {
        {"pages.om-wind", HistoryAggregation::Average, CYD_CYAN, "Speed"},
        {"pages.om-wind", HistoryAggregation::Maximum, CYD_YELLOW, "Gust"},
    };
    const HistoryChartPage windDailyPage = {
        "Daily Wind - 28 Days", windDailySeries, 2, 28 * 86400, 86400, "28 days", " mph",
        0, 2, true, scale, HistoryChartStyle::DailyForecastLine,
    };
    check(!parseDailyForecastHistory(DAILY_WIND_SNAPSHOT, DAILY_WIND_FIELDS, 2, histories),
          "parse daily wind renderer fixture");
    setTestTimezone("UTC12");
    drawHistoryChartFrame(windDailyPage);
    ++status.revision;
    refreshHistoryChartData(windDailyPage, histories, status, false);
    check(windDailyDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "28 days") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "10/28") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "11/24") != graphics.printed.end(),
          "daily wind labels its date endpoints and day count");
    refreshHistoryChartData(windDailyPage, histories, status, false);
    check(windDailyDraws == 1, "unchanged daily wind is not redrawn");
    const double previousWindDivider = windDailyDivider;
    setTestTimezone("UTC-12");
    refreshHistoryChartData(windDailyPage, histories, status, false);
    check(windDailyDraws == 2 && windDailyDivider == previousWindDivider + 86400,
          "daily wind divider moves on date change without a new feed revision");
    check(!parseDailyForecastHistory("[]", DAILY_WIND_FIELDS, 2, histories),
          "parse empty daily wind fixture");
    ++status.revision;
    refreshHistoryChartData(windDailyPage, histories, status, false);
    check(windDailyDraws == 2 && graphics.printed.back() == "No daily readings",
          "empty daily wind shows an explicit message");
    static const HistoryChartSeries trendSeries[] = {
        {"pages.baro-trend", HistoryAggregation::Minimum, CYD_GREEN, "Low"},
        {"pages.baro-trend", HistoryAggregation::Maximum, CYD_GREEN, "High"},
        {"pages.baro-trend", HistoryAggregation::Average, COLOR_TEXT, "Average"},
    };
    const HistoryChartPage trendPage = {
        "Barometer Trend", trendSeries, 3, 72 * 3600, 10800, "3 days", " hPa",
        1, 1, false, scale, HistoryChartStyle::PressureTrendBars,
    };
    static SnapshotHistoryResult trends[3];
    for (size_t s = 0; s < 3; ++s)
    {
        auto &history = trends[s];
        history.startUtc = 1794092400;
        history.endUtc = history.startUtc + 25 * 10800;
        history.bucketSeconds = 10800;
        history.sampleCount = 25;
        history.aggregation = trendSeries[s].aggregation;
        history.buckets.resize(25);
        for (size_t i = 0; i < 25; ++i)
        {
            history.buckets[i].startUtc = history.startUtc + i * 10800;
            history.buckets[i].count = 1;
            history.buckets[i].latest = (s == 0 ? 1018 : s == 1 ? 1020 : 1018.25) + i * 0.1;
        }
        history.minimum = history.buckets.front().latest;
        history.maximum = history.buckets.back().latest;
    }
    drawHistoryChartFrame(trendPage);
    ++status.revision;
    failAllocation = true;
    refreshHistoryChartData(trendPage, trends, status, false);
    check(trendDraws == 0 && graphics.printed.back() == "Not enough memory for chart",
          "trend point allocation failure is visible");
    refreshHistoryChartData(trendPage, trends, status, false);
    check(trendDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "25 bars") !=
              graphics.printed.end(), "trend retries and shows bucket count, not series point count");
    refreshHistoryChartData(trendPage, trends, status, false);
    check(trendDraws == 1, "unchanged trend revision does not redraw");
    refreshHistoryChartData(trendPage, trends, status, true);
    check(trendDraws == 2, "stale trend redraws all three series");
    setTestTimezone("UTC0");
    int64_t bucketStart = 0;
    check(!currentPressureTrendBucket(0, bucketStart), "unset clock has no pressure divider");
    int64_t instant = 0;
    int64_t expected = 0;
    check(parseHistoryTimestamp("2026-11-29T02:59:59Z", instant) &&
          parseHistoryTimestamp("2026-11-29T00:00:00Z", expected) &&
          currentPressureTrendBucket(instant / 1000, bucketStart) && bucketStart == expected / 1000,
          "pressure divider stays at the beginning of the current bucket");
    check(parseHistoryTimestamp("2026-11-29T03:00:00Z", instant) &&
          currentPressureTrendBucket(instant / 1000, bucketStart) && bucketStart == instant / 1000,
          "pressure divider advances exactly at the three-hour boundary");
    check(parseHistoryTimestamp("2026-12-01T00:00:00Z", instant) &&
          currentPressureTrendBucket(instant / 1000, bucketStart) && bucketStart == instant / 1000,
          "pressure divider handles midnight and month rollover");
    const HistoryChartPage pressureForecastPage = {
        "Barometer Forecast", trendSeries, 3, 144 * 3600, 10800, "6 days", " hPa",
        1, 1, false, scale, HistoryChartStyle::PressureForecastTrendBars,
    };
    pressureForecastTest = true;
    drawHistoryChartFrame(pressureForecastPage);
    ++status.revision;
    refreshHistoryChartData(pressureForecastPage, trends, status, false);
    check(trendDraws == 3, "pressure forecast renders its current bucket divider");
    refreshHistoryChartData(pressureForecastPage, trends, status, false);
    check(trendDraws == 3, "unchanged pressure bucket does not redraw");
    const double previousPressureDivider = pressureForecastDivider;
    setTestTimezone("UTC-1");
    refreshHistoryChartData(pressureForecastPage, trends, status, false);
    check(trendDraws == 4 && pressureForecastDivider != previousPressureDivider,
          "pressure divider moves without a new feed revision");
    pressureForecastTest = false;
    static const HistoryChartSeries cloudSeries[] = {
        {"pages.om-sun", HistoryAggregation::Average, CYD_YELLOW, "Sunshine"},
        {"pages.om-sun", HistoryAggregation::Average, CYD_CYAN, "Cloud cover"},
    };
    const HistoryChartPage cloudPage = {
        "Clouds", cloudSeries, 2, 28 * 86400, 86400, "28 days", "%",
        0, 0, true, scale, HistoryChartStyle::CloudBarsLine,
    };
    check(!parseCloudsHistory(CLOUDS_SNAPSHOT, trends), "parse cloud renderer fixture");
    setTestTimezone("UTC12");
    drawHistoryChartFrame(cloudPage);
    ++status.revision;
    failAllocation = true;
    refreshHistoryChartData(cloudPage, trends, status, false);
    check(cloudDraws == 0 && graphics.printed.back() == "Not enough memory for chart",
          "cloud point allocation failure is visible");
    refreshHistoryChartData(cloudPage, trends, status, false);
    check(cloudDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "28 days") !=
              graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "10/28") !=
              graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "11/24") !=
              graphics.printed.end(), "cloud renderer retries and labels the actual date window");
    refreshHistoryChartData(cloudPage, trends, status, false);
    check(cloudDraws == 1, "unchanged Clouds does not redraw");
    refreshHistoryChartData(cloudPage, trends, status, true);
    check(cloudDraws == 2, "stale Clouds redraws its retained data");
    const double previousDivider = cloudDivider;
    setTestTimezone("UTC-12");
    refreshHistoryChartData(cloudPage, trends, status, true);
    check(cloudDraws == 3 && cloudDivider == previousDivider + 86400,
          "local date rollover moves divider without a feed revision or stale-state change");
    refreshHistoryChartData(cloudPage, trends, status, true);
    check(cloudDraws == 3, "new local date is cached after successful redraw");
    check(!parseCloudsHistory("[]", trends), "parse empty clouds fixture");
    ++status.revision;
    refreshHistoryChartData(cloudPage, trends, status, false);
    check(cloudDraws == 3 && graphics.printed.back() == "No cloud/sunshine readings",
          "empty Clouds shows an explicit message without claiming a past-only window");
    static const HistoryChartSeries precipitationSeries[] = {
        {"pages.om-precip", HistoryAggregation::Average, CYD_CYAN, "Rain"},
        {"pages.om-precip", HistoryAggregation::Average, CYD_MAGENTA, "Showers"},
        {"pages.om-precip", HistoryAggregation::Average, CYD_WHITE, "Snow"},
    };
    const HistoryChartPage precipitationPage = {
        "Daily Precip", precipitationSeries, 3, 28 * 86400, 86400, "28 days", " hr",
        0, 0, true, scale, HistoryChartStyle::DailyPrecipitationBars,
    };
    check(!parsePrecipitationDailyHistory(
        "[{\"ts\":\"20261113\",\"precip_hours\":12,\"rain_sum\":2,\"showers_sum\":1,\"snowfall_sum\":1},"
        "{\"ts\":\"20261114\",\"precip_hours\":1,\"rain_sum\":0,\"showers_sum\":0,\"snowfall_sum\":0}]",
        trends), "parse daily precipitation renderer fixture");
    setTestTimezone("UTC12");
    drawHistoryChartFrame(precipitationPage);
    ++status.revision;
    refreshHistoryChartData(precipitationPage, trends, status, false);
    check(precipitationDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "2 days") != graphics.printed.end(),
          "daily precipitation renders day count");
    const double previousPrecipitationDivider = precipitationDivider;
    setTestTimezone("UTC-12");
    refreshHistoryChartData(precipitationPage, trends, status, false);
    check(precipitationDraws == 2 && precipitationDivider == previousPrecipitationDivider + 86400,
          "daily precipitation redraws day colors when the local date changes");
    static const HistoryChartSeries hourlySeries[] = {
        {"pages.om-temp-avg", HistoryAggregation::Minimum, CYD_LIGHT_GRAY, "Lower"},
        {"pages.om-temp-avg", HistoryAggregation::Maximum, CYD_LIGHT_GRAY, "Upper"},
        {"pages.om-temp-avg", HistoryAggregation::Average, CYD_MAGENTA, "Temperature"},
    };
    const HistoryChartPage hourlyPage = {
        "Hourly Temps", hourlySeries, 3, 86400, 3600, "24 hours", " F",
        1, 10, false, scale, HistoryChartStyle::HourlyTemperatureBand,
    };
    check(!parseTemperatureHourlyForecast(HOURLY_TEMPERATURE_SNAPSHOT, trends),
          "parse hourly temperature renderer fixture");
    setTestTimezone("UTC0");
    drawHistoryChartFrame(hourlyPage);
    ++status.revision;
    failAllocation = true;
    refreshHistoryChartData(hourlyPage, trends, status, false, 32);
    check(hourlyTemperatureDraws == 0 && graphics.printed.back() == "Not enough memory for chart",
          "hourly renderer allocation failure is visible");
    refreshHistoryChartData(hourlyPage, trends, status, false, 32);
    check(hourlyTemperatureDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "11/16 00:00") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "24:00") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "24 hours") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "Temperature ") != graphics.printed.end(),
          "hourly page labels temperature and the local midnight-to-midnight axis");
    refreshHistoryChartData(hourlyPage, trends, status, false, 32);
    check(hourlyTemperatureDraws == 1, "unchanged hourly chart is not redrawn");
    const double previousHour = hourlyTemperatureCutoff;
    setTestTimezone("UTC-1");
    refreshHistoryChartData(hourlyPage, trends, status, false, 32);
    check(hourlyTemperatureDraws == 2 && hourlyTemperatureCutoff == previousHour + 3600,
          "color cutoff advances on local hour rollover without a feed revision");
    refreshHistoryChartData(hourlyPage, trends, status, true, 32);
    check(hourlyTemperatureDraws == 3, "hourly stale data remains drawable");
    check(!parseTemperatureHourlyForecast("[]", trends), "parse empty hourly renderer fixture");
    ++status.revision;
    refreshHistoryChartData(hourlyPage, trends, status, false, 32);
    check(hourlyTemperatureDraws == 3 && graphics.printed.back() == "No hourly temperatures",
          "empty hourly chart has an explicit message");

    static const HistoryChartSeries humidityHourlySeries[] = {
        {"pages.om-humid-avg", HistoryAggregation::Minimum, CYD_LIGHT_GRAY, "Lower"},
        {"pages.om-humid-avg", HistoryAggregation::Maximum, CYD_LIGHT_GRAY, "Upper"},
        {"pages.om-humid-avg", HistoryAggregation::Average, CYD_MAGENTA, "Humidity"},
    };
    const HistoryChartPage humidityHourlyPage = {
        "Hourly Humidity", humidityHourlySeries, 3, 86400, 3600, "24 hours", " %",
        0, 10, false, humidityScale, HistoryChartStyle::HourlyHumidityBand,
    };
    check(!parseHumidityHourlyForecast(HOURLY_HUMIDITY_SNAPSHOT, trends),
          "parse hourly humidity renderer fixture");
    setTestTimezone("UTC0");
    drawHistoryChartFrame(humidityHourlyPage);
    ++status.revision;
    refreshHistoryChartData(humidityHourlyPage, trends, status, false);
    check(hourlyHumidityDraws == 1 &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "11/16 00:00") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "24:00") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "3 hours") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "Humidity ") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "+/-1 SD ") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "Past  ") != graphics.printed.end() &&
          std::find(graphics.printed.begin(), graphics.printed.end(), "Forecast (%)") != graphics.printed.end(),
          "hourly humidity labels its statistical band, colored lines and local-day axis");
    refreshHistoryChartData(humidityHourlyPage, trends, status, false);
    check(hourlyHumidityDraws == 1, "unchanged hourly humidity chart is not redrawn");
    const double previousHumidityHour = hourlyHumidityCutoff;
    setTestTimezone("UTC-1");
    refreshHistoryChartData(humidityHourlyPage, trends, status, false);
    check(hourlyHumidityDraws == 2 &&
          hourlyHumidityCutoff != previousHumidityHour,
          "humidity forecast cutoff advances on local hour rollover");
    check(!parseHumidityHourlyForecast("[]", trends),
          "parse empty hourly humidity renderer fixture");
    ++status.revision;
    refreshHistoryChartData(humidityHourlyPage, trends, status, false);
    check(hourlyHumidityDraws == 2 && graphics.printed.back() == "No hourly humidity",
          "empty hourly humidity chart has an explicit message");

    std::printf("PASS: %zu history renderer memory checks\n", checks);
    return 0;
}
