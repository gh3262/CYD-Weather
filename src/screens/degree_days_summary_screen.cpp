#include "app.h"

#include "adafruitio/adafruitio_manager.h"
#include "screens/degree_days_summary_values.h"

static const char *const SUMMARY_FEED = "pages.p09-hdd";
static const char *const SUMMARY_ROWS[] = {
    "Today", "- Today (hst)", "Month to Date", "- Month to Date (hst)",
    "Past 30 Days", "- Past 30 Days (hst)",
};
static const size_t SUMMARY_ROW_COUNT = sizeof(SUMMARY_ROWS) / sizeof(SUMMARY_ROWS[0]);
static const int SUMMARY_VALUE_CENTERS[] = {207, 279};
static String renderedValues[SUMMARY_ROW_COUNT][2];
static String lastPayload;
static bool forceRender = true;

static void printCentered(const char *text, int center, int baseline)
{
    int16_t x1, y1;
    uint16_t width, height;
    gfx->getTextBounds(text, 0, 0, &x1, &y1, &width, &height);
    gfx->setCursor(center - static_cast<int>(width) / 2 - x1, baseline);
    gfx->print(text);
}

void refreshDegreeDaysSummaryResults()
{
    DegreeDaysSummaryValues values;
    String payload;
    const bool available = adafruitIOManager.getFeedValue(SUMMARY_FEED, payload);
    const char *error = available ? parseDegreeDaysSummaryValues(payload.c_str(), values) : nullptr;
    if (error && (forceRender || payload != lastPayload))
        Serial.printf("Degree Days summary: invalid %s: %s.\n", SUMMARY_FEED, error);
    lastPayload = payload;

    setBodyFont();
    gfx->setTextSize(1);
    for (size_t row = 0; row < SUMMARY_ROW_COUNT; ++row)
    {
        String current[2];
        bool changed = forceRender;
        for (size_t column = 0; column < 2; ++column)
        {
            current[column] = available && !error ? String(values[row * 2 + column], 1) : String("--");
            changed = changed || current[column] != renderedValues[row][column];
        }
        if (!changed)
            continue;

        const int baseline = 78 + static_cast<int>(row) * 21;
        gfx->fillRect(0, baseline - 14, SCREEN_WIDTH, 21, COLOR_BACKGROUND);
        gfx->setTextColor(row % 2 == 0 ? CYD_YELLOW : CYD_WHITE);
        gfx->setCursor(4, baseline);
        gfx->print(SUMMARY_ROWS[row]);
        for (size_t column = 0; column < 2; ++column)
        {
            printCentered(current[column].c_str(), SUMMARY_VALUE_CENTERS[column], baseline);
            renderedValues[row][column] = current[column];
        }
    }
    forceRender = false;
    setDefaultFont();
    gfx->setTextSize(2);
}

void drawDegreeDaysSummaryScreen()
{
    const char *feeds[] = {SUMMARY_FEED};
    if (!adafruitIOManager.setActiveFeeds(feeds, 1))
        Serial.printf("Degree Days summary: could not activate %s.\n", SUMMARY_FEED);

    clearScreen(COLOR_BACKGROUND);
    titleBar("Degree Days Summary");
    setBodyFont();
    gfx->setTextSize(1);
    gfx->setTextColor(CYD_CYAN);
    gfx->setCursor(4, 50);
    gfx->print("Time frame");
    printCentered("Heating", SUMMARY_VALUE_CENTERS[0], 44);
    printCentered("Cooling", SUMMARY_VALUE_CENTERS[1], 44);
    printCentered("DD", SUMMARY_VALUE_CENTERS[0], 59);
    printCentered("DD", SUMMARY_VALUE_CENTERS[1], 59);
    forceRender = true;
    refreshDegreeDaysSummaryResults();
    drawNav1("Back");
    drawNav4("Home");
}

void enterDegreeDaysSummaryScreen()
{
    state.currentScreen = SCREEN_DEGREE_DAYS_SUMMARY;
    drawCurrentScreen();
}

void handleDegreeDaysSummaryTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterDegreeDaysScreen();
}
