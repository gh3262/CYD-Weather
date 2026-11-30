#ifndef LINE_CHART_WIDGET_H
#define LINE_CHART_WIDGET_H

#include <Arduino.h>

struct LineChartPoint
{
    double x;
    // NaN represents a missing reading and breaks the line.
    double y;
};

struct LineChartWidgetOptions
{
    int x;
    int y;
    int width;
    int height;
    double minimumX;
    double maximumX;
    double minimumY;
    double maximumY;
    bool showAxes;
    bool showGrid;
    bool showPointMarkers;
    bool showYScale;
    double yTickInterval;
    double yLabelInterval;
    unsigned int yLabelDecimalPlaces;
    uint16_t backgroundColor;
    uint16_t lineColor;
    uint16_t axisColor;
    uint16_t gridColor;
    uint16_t labelColor;
    uint16_t zeroBarColor;
    // NaN disables the dashed Past/Forecast divider; otherwise an X-axis value.
    double pastForecastX;
    // Positive interval colors this slot yellow and later slots green; zero disables.
    double forecastBarInterval;
    // NaN disables the dashed horizontal reference line.
    double referenceLineY;
    uint16_t referenceLineColor;
    // NaN keeps each series' color; segments after this X use futureLineColor.
    double futureLineStartX;
    uint16_t futureLineColor;
    // Floating ranges span [X, X + width] instead of being centered on X.
    bool rangeBarsStartAtX;
    int lineWidth;

    LineChartWidgetOptions();
};

// One line on a chart; series share the options' axes, ranges, and scale.
struct LineChartSeries
{
    const LineChartPoint *points;
    size_t pointCount;
    uint16_t color;
};

// Points must have finite, nondecreasing X values. Y may be finite or NaN.
// Empty data draws an empty chart, not a zero-valued line. No data is retained.
// Each call redraws only the widget rectangle; out-of-range lines are clipped.
// Draws one series in options.lineColor.
bool drawLineChartWidget(const LineChartWidgetOptions &options,
                         const LineChartPoint *points, size_t pointCount);
// Series are drawn in order, so later series appear on top where lines cross.
// Every series is validated before anything is drawn.
bool drawLineChartSeriesWidget(const LineChartWidgetOptions &options,
                         const LineChartSeries *series, size_t seriesCount);

// Shares the line chart's axes/scale. X is each bar's center; width is in X units.
// Y must be nonnegative (or NaN to omit a bar), and minimumY must be zero.
// Optional zero markers use zeroBarColor and a pixel height clipped to the plot.
bool drawBarChartWidget(const LineChartWidgetOptions &options,
                        const LineChartPoint *points, size_t pointCount,
                        double barWidth, int zeroBarHeight = 0);

// Zero-based bars with an independent line drawn above them. Series share X.
// Null bars are omitted; null line values break the line.
bool drawBarLineChartWidget(const LineChartWidgetOptions &options,
                            const LineChartPoint *bars, const LineChartPoint *line,
                            size_t pointCount, double barWidth, uint16_t lineColor);

// Two zero-based bar series with an independent line drawn on top.
bool drawTwoBarLineChartWidget(const LineChartWidgetOptions &options,
                               const LineChartPoint *first, const LineChartPoint *second,
                               const LineChartPoint *line, size_t pointCount,
                               double barWidth, uint16_t secondColor, uint16_t lineColor);

// Cumulative rain, rain+showers, and total wet hours on a 0-24 hour scale.
// Missing composition is shown in dark gray; missing hours omit the day.
bool drawPrecipitationChartWidget(const LineChartWidgetOptions &options,
                                  const LineChartPoint *rain,
                                  const LineChartPoint *showers,
                                  const LineChartPoint *hours, size_t pointCount,
                                  double barWidth);

// Paired points must share X; each bar spans lower.y to upper.y, including
// negative values. NaN at either endpoint omits that day; equal values draw
// a one-pixel bar. Uses options.lineColor.
bool drawFloatingBarChartWidget(const LineChartWidgetOptions &options,
                                const LineChartPoint *lower,
                                const LineChartPoint *upper, size_t pointCount,
                                double barWidth);

// Pressure range colors: green <= 0.8, yellow > 0.8, orange > 1.5 hPa.
// Average points must share X and lie within each range. Ticks use labelColor.
bool drawPressureTrendChartWidget(const LineChartWidgetOptions &options,
                                 const LineChartPoint *lower,
                                 const LineChartPoint *upper,
                                 const LineChartPoint *average, size_t pointCount,
                                 double barWidth);

// Draw a uniform floating range, then an independent line on the same axes.
// All three series share X; the line need not fall within the range.
bool drawFloatingBarLineChartWidget(const LineChartWidgetOptions &options,
                                    const LineChartPoint *lower,
                                    const LineChartPoint *upper,
                                    const LineChartPoint *line, size_t pointCount,
                                    double barWidth, uint16_t lineColor);

#endif
