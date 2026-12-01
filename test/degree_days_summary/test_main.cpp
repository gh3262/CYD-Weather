#include "app.h"
#include "screens/degree_days_summary_values.h"
#include "screens/snapshot_history_page.h"

#include <cstdio>
#include <cstdlib>
#include <string>

static const char *const sample =
    "{\"hdd_30d\":380.29998779296875,\"cdd_30d\":7.099999904632568,"
    "\"historic_hdd_30d\":385.3,\"historic_cdd_30d\":8.2,"
    "\"hdd_mtd\":0.0,\"cdd_mtd\":0.0,\"historic_hdd_mtd\":0.0,"
    "\"historic_cdd_mtd\":0.0,\"hdd_today\":19.100000381469727,"
    "\"cdd_today\":0.0,\"historic_hdd_today\":19.5,\"historic_cdd_today\":0.0}";

TestSerial Serial;
AdafruitIOManager adafruitIOManager;
AppState state = {SCREEN_DETAILS};
static TestGraphics graphics;
TestGraphics *gfx = &graphics;
static std::string activeFeed;
static std::string payload;
static bool feedAvailable = false;
static std::string navLabels[4];
static size_t checks = 0;

static void check(bool condition, const char *message)
{
    ++checks;
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

bool AdafruitIOManager::setActiveFeeds(const char *const feeds[], size_t count)
{
    check(count == 1, "activate exactly one feed");
    activeFeed = feeds[0];
    return true;
}
bool AdafruitIOManager::getFeedValue(const char *key, String &value) const
{
    check(activeFeed == key, "read the active feed");
    if (!feedAvailable)
        return false;
    value = payload.c_str();
    return true;
}
void drawSnapshotHistoryPage(const HistoryChartPage &, const char *key,
                             const SnapshotHistoryField *, double)
{
    const char *feeds[] = {key};
    adafruitIOManager.setActiveFeeds(feeds, 1);
}
void refreshSnapshotHistoryPage(const HistoryChartPage &) {}
void clearScreen(uint16_t) { graphics.textRecords.clear(); }
void titleBar(const char *) {}
void setDefaultFont() { gfx->setFont(0); }
void drawNav1(const char *label) { navLabels[0] = label; }
void drawNav2(const char *label) { navLabels[1] = label; }
void drawNav3(const char *label) { navLabels[2] = label; }
void drawNav4(const char *label) { navLabels[3] = label; }
bool navPressed1(int x, int) { return x == 1; }
bool navPressed2(int x, int) { return x == 2; }
void enterDetailsScreen() { state.currentScreen = SCREEN_DETAILS; }
void drawCurrentScreen()
{
    if (state.currentScreen == SCREEN_DEGREE_DAYS)
        drawDegreeDaysScreen();
    else if (state.currentScreen == SCREEN_DEGREE_DAYS_SUMMARY)
        drawDegreeDaysSummaryScreen();
}

static bool hasTextAt(const char *text, int y)
{
    for (const TestGraphics::Text &record : graphics.textRecords)
        if (record.text == text && record.y == y)
            return true;
    return false;
}

int main()
{
    DegreeDaysSummaryValues values = {};
    check(!parseDegreeDaysSummaryValues(sample, values), "parse supplied object");
    const DegreeDaysSummaryValues expected = {
        19.1f, 0, 19.5f, 0, 0, 0, 0, 0, 380.3f, 7.1f, 385.3f, 8.2f,
    };
    for (size_t i = 0; i < values.size(); ++i)
    {
        if (std::fabs(values[i] - expected[i]) >= 0.0001f)
            std::fprintf(stderr, "field %zu: expected %.6f, got %.6f\n",
                         i, static_cast<double>(expected[i]), static_cast<double>(values[i]));
        check(std::fabs(values[i] - expected[i]) < 0.0001f,
              "map feed field to requested row position");
    }
    const DegreeDaysSummaryValues parsed = values;
    for (const char *invalid : {
        "", "[]", "{}", "{\"hdd_today\":1}", "{\"hdd_today\":null}",
        "{\"hdd_today\":\"1\"}", "not json",
        "{\"hdd_today\":1,\"cdd_today\":0,\"historic_hdd_today\":0,"
        "\"historic_cdd_today\":0,\"hdd_mtd\":0,\"cdd_mtd\":0,"
        "\"historic_hdd_mtd\":0,\"historic_cdd_mtd\":0,\"hdd_30d\":0,"
        "\"cdd_30d\":0,\"historic_hdd_30d\":0,\"historic_cdd_30d\":1e100}",
    })
    {
        check(parseDegreeDaysSummaryValues(invalid, values) != nullptr,
              "reject invalid or incomplete object");
        check(values == parsed, "invalid object leaves values unchanged");
    }
    for (const char *replacement : {"null", "\"19.1\"", "true", "[]"})
    {
        std::string invalid(sample);
        const std::string original = "19.100000381469727";
        invalid.replace(invalid.find(original), original.size(), replacement);
        check(parseDegreeDaysSummaryValues(invalid.c_str(), values) != nullptr &&
              values == parsed, "reject a nonnumeric field in an otherwise complete object");
    }
    check(!parseDegreeDaysSummaryValues(sample, values), "recover after invalid data");

    enterDegreeDaysScreen();
    check(activeFeed == "pages.om-hdd" && navLabels[1] == "Summary",
          "chart offers Summary");
    handleDegreeDaysTouch(2, 0);
    check(state.currentScreen == SCREEN_DEGREE_DAYS_SUMMARY &&
          activeFeed == "pages.p09-hdd", "Summary activates its feed");
    check(hasTextAt("--", 78) && hasTextAt("--", 183),
          "unavailable feed displays placeholders");
    payload = sample;
    feedAvailable = true;
    graphics.textRecords.clear();
    refreshDegreeDaysSummaryResults();
    const char *const labels[] = {"Today", "-Today (hst)", "Month to Date",
        "-Month to Date (hst)", "Past 30 Days", "-Past 30 Days (hst)"};
    const char *const heating[] = {"19.1", "19.5", "0.0", "0.0", "380.3", "385.3"};
    const char *const cooling[] = {"0.0", "0.0", "0.0", "0.0", "7.1", "8.2"};
    check(graphics.textRecords.size() == 18, "render three cells per row");
    for (size_t row = 0; row < 6; ++row)
    {
        const int baseline = 78 + static_cast<int>(row) * 21;
        const TestGraphics::Text &label = graphics.textRecords[row * 3];
        const TestGraphics::Text &heat = graphics.textRecords[row * 3 + 1];
        const TestGraphics::Text &cool = graphics.textRecords[row * 3 + 2];
        check(label.text == labels[row] && label.y == baseline && label.x == 4 &&
              heat.text == heating[row] && heat.y == baseline && heat.x > label.x &&
              cool.text == cooling[row] && cool.y == baseline && cool.x > heat.x,
              "render each requested row in label/heating/cooling order");
        const uint16_t valueColor = row % 2 == 0 ? CYD_YELLOW : CYD_WHITE;
        check(label.color == valueColor && heat.color == valueColor && cool.color == valueColor,
              "current rows are yellow and historic rows are white");
    }
    graphics.textRecords.clear();
    refreshDegreeDaysSummaryResults();
    check(graphics.textRecords.empty(), "unchanged feed does not redraw rows");
    payload = "{}";
    refreshDegreeDaysSummaryResults();
    check(hasTextAt("--", 78) && hasTextAt("--", 183),
          "invalid update displays placeholders");
    payload = sample;
    refreshDegreeDaysSummaryResults();
    check(hasTextAt("385.3", 183), "valid update recovers");
    handleDegreeDaysSummaryTouch(1, 0);
    check(state.currentScreen == SCREEN_DEGREE_DAYS && activeFeed == "pages.om-hdd",
          "Back returns to chart and its feed");
    handleDegreeDaysTouch(1, 0);
    check(state.currentScreen == SCREEN_DETAILS, "chart Back returns to Details");
    std::printf("PASS: %zu degree-days summary checks\n", checks);
}
