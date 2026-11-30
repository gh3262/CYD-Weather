#include "app.h"
#include "screens/barometer_history_scale.h"
#include "screens/snapshot_history_page.h"

static const HistoryChartSeries PRESSURE_TREND_SERIES[] = {
    {"pages.baro-trend", HistoryAggregation::Minimum, CYD_GREEN, "Low"},
    {"pages.baro-trend", HistoryAggregation::Maximum, CYD_GREEN, "High"},
    {"pages.baro-trend", HistoryAggregation::Average, COLOR_TEXT, "Average"},
};
static const HistoryChartSeries PRESSURE_FORECAST_TREND_SERIES[] = {
    {"pages.baro-forecasttrend", HistoryAggregation::Minimum, CYD_GREEN, "Low"},
    {"pages.baro-forecasttrend", HistoryAggregation::Maximum, CYD_GREEN, "High"},
    {"pages.baro-forecasttrend", HistoryAggregation::Average, COLOR_TEXT, "Average"},
};
static const SnapshotHistoryField PRESSURE_TREND_FIELDS[] = {
    {"min", HistoryAggregation::Minimum},
    {"max", HistoryAggregation::Maximum},
    {"average", HistoryAggregation::Average},
};

static Screen forecastBackScreen = SCREEN_BAROMETER_TREND;

static HistoryChartPage pressureTrendPage(bool forecast = false)
{
    return {
        forecast ? "Barometer Forecast" : "Barometer Trend",
        forecast ? PRESSURE_FORECAST_TREND_SERIES : PRESSURE_TREND_SERIES,
        3,
        (forecast ? 144U : 72U) * 3600U,
        3U * 3600U,
        forecast ? "6 days" : "3 days",
        " hPa",
        1,
        1.0,
        false,
        pressureHistoryScale,
        forecast ? HistoryChartStyle::PressureForecastTrendBars : HistoryChartStyle::PressureTrendBars,
    };
}

void refreshBarometerTrendResults()
{
    refreshSnapshotHistoryPage(pressureTrendPage());
}

void drawBarometerTrendScreen()
{
    drawSnapshotHistoryPage(pressureTrendPage(), "pages.baro-trend", PRESSURE_TREND_FIELDS);
    drawNav2("Forecast");
    drawNav3("History");
}

void enterBarometerTrendScreen()
{
    state.currentScreen = SCREEN_BAROMETER_TREND;
    drawCurrentScreen();
}

void handleBarometerTrendTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterBarometerScreen();
    else if (navPressed2(x, y))
        enterBarometerForecastTrendScreen();
    else if (navPressed3(x, y))
        enterBarometerHistoryScreen();
}

void refreshBarometerForecastTrendResults()
{
    refreshSnapshotHistoryPage(pressureTrendPage(true));
}

void drawBarometerForecastTrendScreen()
{
    drawSnapshotHistoryPage(pressureTrendPage(true), "pages.baro-forecasttrend", PRESSURE_TREND_FIELDS);
    drawNav2("Trend");
    drawNav3("History");
}

void enterBarometerForecastTrendScreen()
{
    forecastBackScreen = state.currentScreen;
    state.currentScreen = SCREEN_BAROMETER_FORECAST_TREND;
    drawCurrentScreen();
}

void handleBarometerForecastTrendTouch(int x, int y)
{
    if (navPressed1(x, y))
    {
        if (forecastBackScreen == SCREEN_BAROMETER_HISTORY)
            enterBarometerHistoryScreen();
        else
            enterBarometerTrendScreen();
    }
    else if (navPressed2(x, y))
        enterBarometerTrendScreen();
    else if (navPressed3(x, y))
        enterBarometerHistoryScreen();
}
