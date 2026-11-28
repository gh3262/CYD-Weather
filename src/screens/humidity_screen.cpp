#include "app.h"

#include <Fonts/FreeMono9pt7b.h>

#include "adafruitio/adafruitio_manager.h"
#include "screens/humidity_page_values.h"

static const int HUMIDITY_HEADER_BASELINE = 47;
static const int HUMIDITY_FIRST_ROW_BASELINE = 76;
static const int HUMIDITY_ROW_SPACING = 19;
static const int HUMIDITY_COLUMN_X[4] = {8, 120, 180, 247};
static const int HUMIDITY_HEADER_COLUMN_X[4] = {8, 105, 175, 252};
static const size_t HUMIDITY_VALUE_COUNT = 3;

struct HumidityRow
{
    const char *time;
};

static const HumidityRow HUMIDITY_ROWS[] = {
    {"Current"}, {"1 Hour"}, {"2 Hours"}, {"6 Hours"}, {"12 Hours"}, {"24 Hours"},
};

static const size_t HUMIDITY_ROW_COUNT =
    sizeof(HUMIDITY_ROWS) / sizeof(HUMIDITY_ROWS[0]);
static String renderedHumidityValues[HUMIDITY_ROW_COUNT][HUMIDITY_VALUE_COUNT];
static bool forceHumidityRender = true;
static const char *const HUMIDITY_FEEDS[] = {"pages.p07-humid"};
static String lastHumidityPayload;

void refreshHumidityResults()
{
    HumidityPageValues pageValues;
    String payload;
    const bool available = adafruitIOManager.getFeedValue(HUMIDITY_FEEDS[0], payload);
    const char *error = available
        ? parseHumidityPageValues(payload.c_str(), pageValues) : nullptr;
    if (error && (forceHumidityRender || payload != lastHumidityPayload))
        Serial.printf("Humidity: invalid %s: %s.\n", HUMIDITY_FEEDS[0], error);
    lastHumidityPayload = payload;

    gfx->setFont(FONT_MONO_SMALL);
    gfx->setTextSize(1);
    gfx->setTextColor(COLOR_TEXT);

    for (size_t row = 0; row < HUMIDITY_ROW_COUNT; ++row)
    {
        String values[HUMIDITY_VALUE_COUNT];
        bool changed = forceHumidityRender;
        for (size_t column = 0; column < HUMIDITY_VALUE_COUNT; ++column)
        {
            values[column] = available && !error
                ? String(pageValues[row * HUMIDITY_VALUE_COUNT + column].data())
                : String("--");
            if (values[column].isEmpty())
                values[column] = "--";
            if (column == 0 && values[column] != "--")
                values[column] += "%";
            changed = changed || values[column] != renderedHumidityValues[row][column];
        }
        if (!changed)
            continue;

        const int baseline = HUMIDITY_FIRST_ROW_BASELINE +
            static_cast<int>(row) * HUMIDITY_ROW_SPACING;
        gfx->fillRect(0, baseline - 14, SCREEN_WIDTH, HUMIDITY_ROW_SPACING,
                      COLOR_BACKGROUND);
        gfx->setCursor(HUMIDITY_COLUMN_X[0], baseline);
        gfx->print(HUMIDITY_ROWS[row].time);
        for (size_t column = 0; column < HUMIDITY_VALUE_COUNT; ++column)
        {
            gfx->setCursor(HUMIDITY_COLUMN_X[column + 1], baseline);
            gfx->print(values[column]);
            renderedHumidityValues[row][column] = values[column];
        }
    }

    forceHumidityRender = false;
    setDefaultFont();
    gfx->setTextSize(2);
}

void drawHumidityScreen()
{
    if (!adafruitIOManager.setActiveFeeds(HUMIDITY_FEEDS, 1))
        Serial.println("Humidity: could not activate pages.p07-humid.");

    clearScreen(COLOR_BACKGROUND);
    titleBar("Humidity");
    gfx->setFont(FONT_MONO_SMALL);
    gfx->setTextSize(1);
    gfx->setTextColor(CYD_CYAN);
    const char *const headers[] = {"Time", "Humid", "Dew Pt", "Temp"};
    for (size_t column = 0; column < 4; ++column)
    {
        gfx->setCursor(HUMIDITY_HEADER_COLUMN_X[column], HUMIDITY_HEADER_BASELINE);
        gfx->print(headers[column]);
    }

    forceHumidityRender = true;
    refreshHumidityResults();
    drawNav1("Back");
    drawNav2("Hourly");
    drawNav4("Home");
}

void enterHumidityScreen()
{
    state.currentScreen = SCREEN_HUMIDITY;
    drawCurrentScreen();
}

void handleHumidityTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterDetailsScreen();
    else if (navPressed2(x, y))
        enterHumidityHourlyScreen();
}
