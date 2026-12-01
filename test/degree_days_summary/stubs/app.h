#ifndef DEGREE_DAYS_SUMMARY_TEST_APP_H
#define DEGREE_DAYS_SUMMARY_TEST_APP_H

#include "../../combined_weather_feeds/stubs/app.h"

static const Screen SCREEN_DEGREE_DAYS = static_cast<Screen>(30);
static const Screen SCREEN_DEGREE_DAYS_SUMMARY = static_cast<Screen>(31);
static const uint16_t CYD_BLUE = 0x001f;

void drawDegreeDaysScreen();
void enterDegreeDaysScreen();
void handleDegreeDaysTouch(int x, int y);
void refreshDegreeDaysResults();
void drawDegreeDaysSummaryScreen();
void enterDegreeDaysSummaryScreen();
void handleDegreeDaysSummaryTouch(int x, int y);
void refreshDegreeDaysSummaryResults();

#endif
