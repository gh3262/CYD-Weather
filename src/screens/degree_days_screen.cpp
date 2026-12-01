#include "app.h"
#include "screens/snapshot_history_page.h"

static const HistoryChartSeries DEGREE_DAYS_SERIES[] = {
    {"pages.om-hdd", HistoryAggregation::Average, CYD_RED, "HDD"},
    {"pages.om-hdd", HistoryAggregation::Average, CYD_BLUE, "CDD"},
    {"pages.om-hdd", HistoryAggregation::Average, CYD_WHITE, "Historic avg"},
};

static HistoryChartScale degreeDaysScale(double, double maximum)
{
    const double raw = maximum / 5.0;
    const double magnitude = pow(10.0, floor(log10(raw)));
    const double normalized = raw / magnitude;
    const double step = max(1.0, (normalized <= 1 ? 1 : normalized <= 2 ? 2 :
                                  normalized <= 5 ? 5 : 10) * magnitude);
    return {step, step};
}

static HistoryChartPage degreeDaysPage()
{
    return {
        "Degree Days", DEGREE_DAYS_SERIES, 3, 28U * 86400U, 86400,
        "28 days", "", 0, 1, true, degreeDaysScale, HistoryChartStyle::DegreeDays,
    };
}

void refreshDegreeDaysResults()
{
    refreshSnapshotHistoryPage(degreeDaysPage());
}

void drawDegreeDaysScreen()
{
    drawSnapshotHistoryPage(degreeDaysPage(), "pages.om-hdd", nullptr);
    drawNav2("Summary");
}

void enterDegreeDaysScreen()
{
    state.currentScreen = SCREEN_DEGREE_DAYS;
    drawCurrentScreen();
}

void handleDegreeDaysTouch(int x, int y)
{
    if (navPressed1(x, y))
        enterDetailsScreen();
    else if (navPressed2(x, y))
        enterDegreeDaysSummaryScreen();
}
