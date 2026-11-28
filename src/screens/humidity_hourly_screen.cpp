#include "app.h"
#include "screens/snapshot_history_page.h"

static const HistoryChartSeries HOURLY_HUMIDITY_SERIES[] = {
    {"pages.om-humid-avg", HistoryAggregation::Minimum, CYD_LIGHT_GRAY, "Lower"},
    {"pages.om-humid-avg", HistoryAggregation::Maximum, CYD_LIGHT_GRAY, "Upper"},
    {"pages.om-humid-avg", HistoryAggregation::Average, CYD_MAGENTA, "Humidity"},
};

static HistoryChartScale hourlyHumidityScale(double, double)
{
    return {10.0, 20.0};
}

static HistoryChartPage hourlyHumidityPage()
{
    return {
        "Hourly Humidity", HOURLY_HUMIDITY_SERIES, 3,
        86400, 3600, "24 hours", " %", 0, 10.0, false,
        hourlyHumidityScale, HistoryChartStyle::HourlyHumidityBand,
    };
}

void refreshHumidityHourlyResults()
{
    refreshSnapshotHistoryPage(hourlyHumidityPage());
}

void drawHumidityHourlyScreen()
{
    drawSnapshotHistoryPage(hourlyHumidityPage(), "pages.om-humid-avg", nullptr);
}

void enterHumidityHourlyScreen()
{
    state.currentScreen = SCREEN_HUMIDITY_HOURLY;
    drawCurrentScreen();
}

void handleHumidityHourlyTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterHumidityScreen();
}
