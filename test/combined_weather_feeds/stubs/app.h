#ifndef COMBINED_WEATHER_TEST_APP_H
#define COMBINED_WEATHER_TEST_APP_H

#include <Arduino.h>
#include <WiFi.h>
#include <cstdio>
#include <vector>

using std::max;

enum Screen
{
    SCREEN_DETAILS,
    SCREEN_TEMPERATURES,
    SCREEN_TEMPERATURE_HISTORY,
    SCREEN_TEMPERATURE_DAILY,
    SCREEN_TEMPERATURE_HOURLY,
    SCREEN_PRECIPITATION,
    SCREEN_PRECIPITATION_DAILY,
    SCREEN_PRECIPITATION_HISTORY,
    SCREEN_WIND,
    SCREEN_WIND_HISTORY,
    SCREEN_WIND_DAILY,
    SCREEN_WIND_DIRECTION,
    SCREEN_CLOUDS,
    SCREEN_BAROMETER,
    SCREEN_BAROMETER_HISTORY,
    SCREEN_BAROMETER_TREND,
    SCREEN_BAROMETER_FORECAST_TREND,
    SCREEN_ASTRONOMICAL,
    SCREEN_AQI,
    SCREEN_HUMIDITY,
    SCREEN_HUMIDITY_HOURLY
};
struct AppState { Screen currentScreen; };
extern AppState state;

static const uint16_t CYD_CYAN = 0x07ff;
static const uint16_t CYD_OLIVE_GREEN = 0x02e0;
static const uint16_t CYD_BLACK = 0x0000;
static const uint16_t CYD_GREEN = 0x07e0;
static const uint16_t CYD_YELLOW = 0xffe0;
static const uint16_t CYD_RED = 0xf800;
static const uint16_t CYD_NAVY = 0x000f;
static const uint16_t COLOR_TEXT = 0xffff;
static const uint16_t COLOR_BACKGROUND = 0;
static const uint16_t COLOR_WARNING = 0xffe0;
static const uint16_t CYD_DARK_GRAY = 0x4208;
static const uint16_t CYD_GRAY = 0x8410;
static const uint16_t CYD_LIGHT_GRAY = 0xc618;
static const uint16_t CYD_MAGENTA = 0xf81f;
static const uint16_t CYD_WHITE = 0xffff;
static const int FONT_MONO_SMALL = 1;
static const int SCREEN_WIDTH = 320;
static const int HEADER_HEIGHT = 28;
static const int NAV_Y = 210;

struct TestGraphics
{
    struct Text { std::string text; int x, y, size; uint16_t color; int font; };
    struct RoundedRect { int x, y, width, height; uint16_t color; };
    std::vector<std::string> printed;
    std::vector<Text> textRecords;
    std::vector<RoundedRect> roundedRects;
    std::vector<RoundedRect> rects;
    int cursorX = 0, cursorY = 0, textSize = 1;
    int currentFont = 0;
    uint16_t textColor = 0;
    void setFont(int font) { currentFont = font; }
    void getTextBounds(const char *text, int x, int y, int16_t *x1, int16_t *y1,
                       uint16_t *w, uint16_t *h)
    {
        *x1 = x + (currentFont == 2 ? 1 : 0);
        *y1 = y - (currentFont == 2 ? 13 : 0);
        *w = 0;
        for (const char *p = text; *p; ++p)
            *w += currentFont == 2 ? (*p == 'i' || *p == 'l' || *p == ' ' ? 4 : 9) : 6;
        *h = currentFont == 2 ? 17 : 8;
    }
    void setTextSize(int size) { textSize = size; }
    void setTextColor(uint16_t color) { textColor = color; }
    void setTextWrap(bool) {}
    void fillRect(int x, int y, int w, int h, uint16_t color)
    { rects.push_back({x, y, w, h, color}); }
    void fillRoundRect(int x, int y, int w, int h, int, uint16_t color)
    { roundedRects.push_back({x, y, w, h, color}); }
    void setCursor(int x, int y) { cursorX = x; cursorY = y; }
    void print(const char *text)
    {
        printed.emplace_back(text);
        textRecords.push_back({text, cursorX, cursorY, textSize, textColor, currentFont});
    }
    void print(const String &text) { print(text.c_str()); }
    void print(char text) { printed.emplace_back(1, text); }
};
extern TestGraphics *gfx;

inline String formatTemperatureValue(float value, unsigned decimals)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f F (%.1f C)", decimals,
                  static_cast<double>(value), (value - 32.0) / 1.8);
    return String(buffer);
}
void drawCurrentScreen();
void clearScreen(uint16_t);
void titleBar(const char *);
void setDefaultFont();
inline void setBodyFont() { gfx->setFont(2); }
void centerText(const char *, int, uint16_t, int);
void drawNav1(const char *);
void drawNav2(const char *);
void drawNav3(const char *);
void drawNav4(const char *);
bool navPressed1(int, int);
bool navPressed2(int, int);
bool navPressed3(int, int);
void enterDetailsScreen();
void enterTemperatureDailyScreen();
void drawTemperatureDailyScreen();
void refreshTemperatureDailyResults();
void handleTemperatureDailyTouch(int, int);
void enterTemperatureHourlyScreen();
void drawTemperatureHourlyScreen();
void refreshTemperatureHourlyResults();
void handleTemperatureHourlyTouch(int, int);
void enterWindDirectionScreen();
void enterHumidityScreen();
void drawHumidityScreen();
void refreshHumidityResults();
void handleHumidityTouch(int, int);
void enterHumidityHourlyScreen();
void drawHumidityHourlyScreen();
void refreshHumidityHourlyResults();
void handleHumidityHourlyTouch(int, int);
void enterCloudsScreen();
void drawCloudsScreen();
void refreshCloudsResults();
void handleCloudsTouch(int, int);

void enterTemperaturesScreen();
void drawTemperaturesScreen();
void refreshTemperaturesResults();
void handleTemperaturesTouch(int, int);
void enterTemperatureHistoryScreen();
void drawTemperatureHistoryScreen();
void refreshTemperatureHistoryResults();
void handleTemperatureHistoryTouch(int, int);
void enterPrecipitationScreen();
void drawPrecipitationScreen();
void refreshPrecipitationResults();
void handlePrecipitationTouch(int, int);
void enterPrecipitationDailyScreen();
void drawPrecipitationDailyScreen();
void refreshPrecipitationDailyResults();
void handlePrecipitationDailyTouch(int, int);
void enterPrecipitationHistoryScreen();
void drawPrecipitationHistoryScreen();
void refreshPrecipitationHistoryResults();
void handlePrecipitationHistoryTouch(int, int);
void enterWindScreen();
void drawWindScreen();
void refreshWindResults();
void handleWindTouch(int, int);
void enterWindHistoryScreen();
void drawWindHistoryScreen();
void refreshWindHistoryResults();
void handleWindHistoryTouch(int, int);
void enterWindDailyScreen();
void drawWindDailyScreen();
void refreshWindDailyResults();
void handleWindDailyTouch(int, int);
void enterBarometerScreen();
void drawBarometerScreen();
void refreshBarometerResults();
void handleBarometerTouch(int, int);
void enterBarometerHistoryScreen();
void drawBarometerHistoryScreen();
void refreshBarometerHistoryResults();
void handleBarometerHistoryTouch(int, int);
void enterBarometerTrendScreen();
void drawBarometerTrendScreen();
void refreshBarometerTrendResults();
void handleBarometerTrendTouch(int, int);
void enterBarometerForecastTrendScreen();
void drawBarometerForecastTrendScreen();
void refreshBarometerForecastTrendResults();
void handleBarometerForecastTrendTouch(int, int);
void enterAstronomicalScreen();
void drawAstronomicalScreen();
void refreshAstronomicalResults();
void handleAstronomicalTouch(int, int);
void enterAqiScreen();
void drawAqiScreen();
void refreshAqiResults();
void handleAqiTouch(int, int);

#endif
