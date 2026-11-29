#include "app.h"
#include "adafruitio/adafruitio_manager.h"
#include "screens/precipitation_hourly_forecast.h"

static const char *const HOURLY_PRECIPITATION_FEED = "pages.om-hrlyprec";
static const int CHART_X = 72;
static const int HOUR_WIDTH = 10;
static const int BAR_HEIGHT = 32;
static const int FIRST_BASELINE = 91;
static const int DAY_SPACING = 44;
static const uint32_t STALE_AFTER_MS = 2U * 60U * 60U * 1000U;

static HourlyPrecipitationForecast forecast;
static bool feedActive = false;
static bool parsed = false;
static bool hasForecast = false;
static bool failed = false;
static bool rendered = false;
static bool renderedStale = false;
static uint32_t lastRevision = 0;
static uint32_t lastAttemptAt = 0;

static void drawHourlyPrecipitation(bool stale)
{
    gfx->fillRect(0, HEADER_HEIGHT, SCREEN_WIDTH, NAV_Y - HEADER_HEIGHT,
                  COLOR_BACKGROUND);
    setDefaultFont();
    gfx->setTextSize(1);
    gfx->setTextColor(stale ? COLOR_WARNING : COLOR_TEXT);
    gfx->setCursor(4, 33);
    gfx->print(!hasForecast ? (failed ? "Forecast unavailable" :
                              stale ? "Offline" : "Loading forecast...")
                           : stale ? "Stale" : "Hourly chance");
    if (hasForecast)
    {
        const char *const labels[] = {"00", "03", "06", "09", "12",
                                      "15", "18", "21", "24"};
        gfx->setTextColor(CYD_CYAN);
        for (int i = 0; i < 9; ++i)
        {
            gfx->setCursor(CHART_X + (i == 8 ? 228 : i * 30), 45);
            gfx->print(labels[i]);
        }
        const uint16_t colors[] = {CYD_YELLOW, CYD_GRAY, CYD_MAGENTA, CYD_WHITE};
        for (int day = 0; day < 3; ++day)
        {
            const int baseline = FIRST_BASELINE + day * DAY_SPACING;
            gfx->setTextColor(COLOR_TEXT);
            gfx->setCursor(4, baseline - 8);
            gfx->print(forecast.days[day].date);
            for (int hour = 0; hour < 24; ++hour)
            {
                const HourlyPrecipitation &value = forecast.days[day].hours[hour];
                const int height = value.type == 0 ? 1 :
                    max(BAR_HEIGHT / 2,
                        static_cast<int>(value.probability * BAR_HEIGHT / 100.0f + 0.5f));
                gfx->fillRect(CHART_X + hour * HOUR_WIDTH, baseline - height,
                              HOUR_WIDTH, height, colors[value.type]);
            }
            for (int hour = 0; hour <= 24; ++hour)
                gfx->fillRect(CHART_X + hour * HOUR_WIDTH, baseline - BAR_HEIGHT,
                              1, BAR_HEIGHT, CYD_BLACK);
        }
        const char *const legend[] = {"None", "Rain", "Showers", "Snow"};
        const int legendX[] = {4, 72, 140, 238};
        for (int i = 0; i < 4; ++i)
        {
            gfx->setTextColor(colors[i]);
            gfx->setCursor(legendX[i], 188);
            gfx->print(legend[i]);
        }
    }
    gfx->setTextSize(2);
}

void refreshPrecipitationHistoryResults()
{
    uint32_t revision = 0, updatedAt = 0;
    const bool available = feedActive &&
        adafruitIOManager.getFeedValueRevision(HOURLY_PRECIPITATION_FEED, revision) &&
        adafruitIOManager.getFeedUpdatedAt(HOURLY_PRECIPITATION_FEED, updatedAt);
    bool changed = false;
    if (available && (!parsed || revision != lastRevision ||
                      (failed && updatedAt != lastAttemptAt)))
    {
        String payload;
        const char *error = adafruitIOManager.getFeedValue(HOURLY_PRECIPITATION_FEED, payload)
            ? parseHourlyPrecipitationForecast(payload.c_str(), forecast)
            : "could not copy snapshot from feed cache";
        failed = error != nullptr;
        if (error)
            Serial.printf("Hourly Precip: invalid %s: %s.\n", HOURLY_PRECIPITATION_FEED, error);
        else
            hasForecast = true;
        parsed = true;
        lastRevision = revision;
        lastAttemptAt = updatedAt;
        changed = true;
    }
    const bool stale = failed || WiFi.status() != WL_CONNECTED ||
        (hasForecast && (!available || millis() - updatedAt > STALE_AFTER_MS));
    if (!rendered || changed || stale != renderedStale)
    {
        drawHourlyPrecipitation(stale);
        rendered = true;
        renderedStale = stale;
    }
}

void drawPrecipitationHistoryScreen()
{
    parsed = false;
    hasForecast = false;
    rendered = false;
    adafruitIOManager.cancelNumericHistory();
    const char *const feeds[] = {HOURLY_PRECIPITATION_FEED};
    feedActive = adafruitIOManager.setActiveFeeds(feeds, 1);
    failed = !feedActive;
    if (!feedActive)
        Serial.printf("Hourly Precip: could not activate %s.\n", HOURLY_PRECIPITATION_FEED);
    clearScreen(COLOR_BACKGROUND);
    titleBar("Hourly Precip");
    drawNav1("Back");
    drawNav2("Daily");
    drawNav4("Home");
    refreshPrecipitationHistoryResults();
}

void enterPrecipitationHistoryScreen()
{
    state.currentScreen = SCREEN_PRECIPITATION_HISTORY;
    drawCurrentScreen();
}

void handlePrecipitationHistoryTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterPrecipitationScreen();
    else if (navPressed2(x, y))
        enterPrecipitationDailyScreen();
}
