#include <HTTPClient.h>
#include <WiFi.h>
#include <ctime>
#include <cstdio>
#include <utility>

#define private public
#include "adafruitio_manager.h"
#undef private

TestSerial Serial;
TestWiFi WiFi;
uint32_t testMillis = 0;
std::deque<TestHttpResponse> testResponses;
std::vector<std::string> testUrls;
std::function<void()> testOnGet;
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

static std::string record(const char *id, int64_t seconds, const char *value)
{
    const time_t timestamp = static_cast<time_t>(seconds);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&timestamp));
    return std::string("{\"id\":\"") + id + "\",\"created_at\":\"" + text +
        "\",\"value\":\"" + value + "\"}";
}

static void testActiveFeedPriority()
{
    AdafruitIOManager manager;
    check(manager.begin(), "start priority test manager");
    const char *windFeeds[] = {"pages.wind-line"};
    const int wind = manager.findFeed(windFeeds[0]);
    const int background = manager.findFeed("nbr-alerts");
    size_t historyCount = 0;
    check(manager.setActiveFeeds(windFeeds, 1), "activate wind with background backlog");
    check(manager.findDueFeed(testMillis, historyCount) == wind && historyCount == 1,
          "new active page is fetched before earlier due background feeds");

    std::vector<String> values = {String("wind snapshot")};
    manager.publishLatestValues(static_cast<size_t>(wind), 1, values, true);
    check(manager.findDueFeed(testMillis, historyCount) == background,
          "background polling resumes when active page is fresh");
    check(manager.findDueFeed(testMillis + 60000, historyCount) == wind,
          "due active refresh takes priority over background backlog");

    manager.publishLatestValues(static_cast<size_t>(wind), 1, values, false);
    check(manager.findDueFeed(testMillis + 29999, historyCount) == background,
          "failed active page does not block background polling during retry wait");
    check(manager.findDueFeed(testMillis + 30000, historyCount) == wind,
          "active page retry takes priority at the existing retry boundary");

    const char *mixedFeeds[] = {"currentwindspeed", "nws.00"};
    check(manager.setActiveFeeds(mixedFeeds, 2), "activate current and on-demand feeds");
    const int speed = manager.findFeed(mixedFeeds[0]);
    const int forecast = manager.findFeed(mixedFeeds[1]);
    check(manager.findDueFeed(testMillis, historyCount) == speed,
          "active global periodic feed precedes inactive background feeds");
    values = {String("5")};
    manager.publishLatestValues(static_cast<size_t>(speed), 1, values, true);
    check(manager.findDueFeed(testMillis, historyCount) == forecast,
          "active on-demand feed precedes inactive background feeds");
    check(manager.setActiveFeeds(nullptr, 0) &&
          manager.findDueFeed(testMillis, historyCount) == background,
          "navigation away restores background selection and skips inactive pages");
}

int main()
{
    AdafruitIOManager manager;
    check(manager.begin(), "start manager with fake platform");
    NumericHistoryRequest request;
    NumericHistoryResult result;
    NumericHistoryStatus status;
    check(!manager.requestNumericHistory("headline-alert", request),
          "reject text history for numeric API");
    check(!manager.requestNumericHistory("unknown", request), "reject unknown feed");
    check(manager.requestNumericHistory("feed-avg", request), "request numeric history");
    const int64_t now = std::time(nullptr);
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "]",
        {{"Link", "<https://io.adafruit.com/data>;rel=\"next\", "
                  "<https://io.adafruit.com/data?before=opaque%3D%3D>"}}});
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "," +
                                  record("b", now - 20, "60") + "]",
                             {{"Link", "<https://io.adafruit.com/data>"}}});
    manager.processNumericHistory();
    check(!manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Loading, "no partial result published");
    check(manager._numericWorking, "continue staging across worker turns");
    check(testUrls[0].find("limit=100&start_time=") != std::string::npos &&
          testUrls[0].find("&end_time=") != std::string::npos,
          "request uses bounded page and both time boundaries");
    check(testUrls[0].find("%3A") != std::string::npos, "UTC filters URL encoded");
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Ready, "publish only completed window");
    check(result.sampleCount == 2 && result.minimum == 60 && result.maximum == 80,
          "overlapping page deduplication and raw extrema");
    check(result.endUtc - result.startUtc == 86400, "exact rolling 24h window");
    check(testUrls[1].find("&before=opaque%3D%3D") != std::string::npos,
          "opaque pagination cursor retained");
    check(manager._requestCount == 2, "each history page consumes request budget");
    check(!manager._numericWorking, "finished staging released");

    const int feed = manager.findFeed("feed-avg");
    check(manager._feedCache[feed].historyCount == 1 &&
          !manager._feedCache[feed].hasValue, "chart retrieval does not alter latest cache");
    std::vector<String> values;
    int httpStatus = 0;
    uint32_t retryAfterMs = 0;
    testResponses.push_back({200, "{\"value\":\"67.5\"}", {}});
    check(manager.fetchLatestValues(static_cast<size_t>(feed), 1, values,
                                    httpStatus, retryAfterMs) &&
          values.size() == 1 && values[0] == String("67.5"),
          "legacy latest-value response preserved");
    values.clear();
    testResponses.push_back({200, "[{\"value\":\"long alert\"},{\"value\":\"other\"}]", {}});
    check(manager.fetchLatestValues(static_cast<size_t>(feed), 2, values,
                                    httpStatus, retryAfterMs) &&
          values.size() == 2 && values[0] == String("long alert"),
          "legacy value-only alert history preserved");

    testMillis += 60001;
    testResponses.push_back({500, "", {}});
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Failed && result.sampleCount == 2,
          "failed refresh retains complete chart");
    const size_t calls = testUrls.size();
    manager.processNumericHistory();
    check(testUrls.size() == calls, "failed refresh waits before retry");
    testMillis += 30000;
    testResponses.push_back({200, "[]", {{"Link", "<https://io.adafruit.com/data>"}}});
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) && result.sampleCount == 0 &&
          status.state == NumericHistoryState::Ready,
          "successful empty window differs from failure");

    check(manager.requestNumericHistory("feed-avg", request), "start another refresh");
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "]",
        {{"Link", "<https://io.adafruit.com/data>;rel=\"next\", "
                  "<https://io.adafruit.com/data?before=page2>"}}});
    testResponses.push_back({200, "{broken json", {}});
    manager.processNumericHistory();
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Failed && result.sampleCount == 0,
          "mid-pagination failure discards incomplete staging");

    check(manager.requestNumericHistory("feed-avg", request), "start cancellable fetch");
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "]", {}});
    testOnGet = [&manager]() { manager.cancelNumericHistory(); };
    manager.processNumericHistory();
    check(!manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Idle, "discard cancelled in-flight response");
    check(!manager._numericWorking, "cancelled staging freed");
    const size_t cancelledCalls = testUrls.size();
    manager.processNumericHistory();
    check(testUrls.size() == cancelledCalls, "cancelled job makes no further requests");

    check(manager.requestNumericHistory("feed-avg", request), "start throttled request");
    testResponses.push_back({429, "", {{"Retry-After", "45"}}});
    manager.processNumericHistory();
    check(manager._paused && manager._pausedUntil == testMillis + 45000,
          "history throttle pauses shared worker");
    check(!manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Failed, "throttle not an empty window");

    manager._paused = false;
    check(manager.requestNumericHistory("feed-avg", request), "pagination-loop fixture");
    const std::map<std::string, std::string> repeat = {
        {"Link", "<https://io.adafruit.com/data>;rel=\"next\", "
                 "<https://io.adafruit.com/data?before=repeated>"}};
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "]", repeat});
    testResponses.push_back({200, "[" + record("a", now - 10, "80") + "]", repeat});
    manager.processNumericHistory();
    manager.processNumericHistory();
    check(!manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Failed, "repeating cursor rejected");
    check(manager.requestNumericHistory("feed-avg", request), "replace in-flight request");
    testResponses.push_back({200, "[" + record("old", now - 10, "80") + "]", {}});
    testOnGet = [&manager, &request]() {
        NumericHistoryRequest replacement = request;
        replacement.bucketSeconds = 7200;
        check(manager.requestNumericHistory("feed-avg", replacement),
              "reconfigure while fetching");
    };
    manager.processNumericHistory();
    check(!manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Loading,
          "old generation cannot publish into replacement subscription");
    testResponses.push_back({200, "[" + record("new", now - 10, "60") + "]", {}});
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) && result.bucketSeconds == 7200 &&
          result.minimum == 60, "replacement request publishes its own data");

    const char *const windFeeds[] = {"currentwindspeed", "currentwindgust"};
    NumericHistoryRequest windRequests[2];
    for (NumericHistoryRequest &windRequest : windRequests)
    {
        windRequest.windowSeconds = 48 * 3600;
        windRequest.bucketSeconds = 7200;
    }
    windRequests[1].aggregation = HistoryAggregation::Maximum;
    NumericHistoryRequest mismatched[2] = {windRequests[0], windRequests[1]};
    mismatched[1].bucketSeconds = 3600;
    check(!manager.requestNumericHistory(windFeeds, mismatched, 2),
          "reject series with different buckets");
    const char *const mixedFeeds[] = {"currentwindspeed", "headline-alert"};
    check(!manager.requestNumericHistory(mixedFeeds, windRequests, 2),
          "reject non-numeric series");
    check(!manager.requestNumericHistory(windFeeds, windRequests, 0) &&
          !manager.requestNumericHistory(windFeeds, windRequests,
                                         MAX_NUMERIC_HISTORY_SERIES + 1),
          "reject empty or oversized series set");

    check(manager.requestNumericHistory(windFeeds, windRequests, 2), "request two series");
    const size_t firstWindUrl = testUrls.size();
    testResponses.push_back({200, "[" + record("s1", now - 10, "12") + "]",
        {{"Link", "<https://io.adafruit.com/data>;rel=\"next\", "
                  "<https://io.adafruit.com/data?before=speed2>"}}});
    testResponses.push_back({200, "[" + record("s2", now - 4000, "4") + "]",
                             {{"Link", "<https://io.adafruit.com/data>"}}});
    testResponses.push_back({200, "[" + record("g1", now - 10, "25") + "," +
                                  record("g2", now - 20, "18") + "]",
                             {{"Link", "<https://io.adafruit.com/data>"}}});
    NumericHistoryResult windResults[2];
    manager.processNumericHistory();
    manager.processNumericHistory();
    check(!manager.getNumericHistory(windResults, 2, status) &&
          status.state == NumericHistoryState::Loading && manager._numericWorking,
          "first finished series is not published alone");
    manager.processNumericHistory();
    check(manager.getNumericHistory(windResults, 2, status) &&
          status.state == NumericHistoryState::Ready, "publish all series together");
    check(testUrls.size() == firstWindUrl + 3 &&
          testUrls[firstWindUrl].find("/feeds/currentwindspeed/") != std::string::npos &&
          testUrls[firstWindUrl + 1].find("&before=speed2") != std::string::npos &&
          testUrls[firstWindUrl + 2].find("/feeds/currentwindgust/") != std::string::npos,
          "series fetched in request order with their own pagination");
    const std::string speedQuery =
        testUrls[firstWindUrl].substr(testUrls[firstWindUrl].find('?'));
    const std::string gustQuery =
        testUrls[firstWindUrl + 2].substr(testUrls[firstWindUrl + 2].find('?'));
    check(speedQuery == gustQuery, "second series reuses the first series time window");
    check(windResults[0].sampleCount == 2 && windResults[0].maximum == 12 &&
          windResults[0].aggregation == HistoryAggregation::Average &&
          windResults[1].sampleCount == 2 && windResults[1].maximum == 25 &&
          windResults[1].aggregation == HistoryAggregation::Maximum,
          "each series keeps its own samples and aggregation");
    check(windResults[0].startUtc == windResults[1].startUtc &&
          windResults[0].endUtc == windResults[1].endUtc &&
          windResults[0].endUtc - windResults[0].startUtc == 48 * 3600 &&
          windResults[1].bucketSeconds == 7200, "series share the exact window");
    check(manager.getNumericHistory(result, status) && result.maximum == 12,
          "single-result read returns the first series");
    NumericHistoryResult tooMany[MAX_NUMERIC_HISTORY_SERIES + 1];
    check(!manager.getNumericHistory(tooMany, MAX_NUMERIC_HISTORY_SERIES + 1, status),
          "cannot read more series than requested");

    check(manager.requestNumericHistory(windFeeds, windRequests, 2), "refresh two series");
    testResponses.push_back({200, "[" + record("s3", now - 10, "30") + "]",
                             {{"Link", "<https://io.adafruit.com/data>"}}});
    testResponses.push_back({500, "", {}});
    manager.processNumericHistory();
    manager.processNumericHistory();
    check(manager.getNumericHistory(windResults, 2, status) &&
          status.state == NumericHistoryState::Failed &&
          windResults[0].maximum == 12 && windResults[1].maximum == 25,
          "later series failure keeps every previous series result");
    check(!manager._numericWorking, "failed multi-series staging released");
    NumericHistoryRequest daily;
    daily.windowSeconds = 14U * 86400U;
    daily.bucketSeconds = 86400;
    daily.aggregation = HistoryAggregation::Maximum;
    daily.window = HistoryWindow::CompletedUtcDays;
    check(manager.requestNumericHistory("omp-totprec", daily),
          "precipitation feed supports completed daily history");
    int64_t midnight = 0;
    check(completedHistoryEndUtc(now, midnight), "local calendar window endpoint");
    const size_t dailyUrl = testUrls.size();
    for (int page = 0; page < 2; ++page)
    {
        std::string json = "[";
        const int first = page * 100;
        const int last = page == 0 ? 100 : 154;
        for (int i = first; i < last; ++i)
        {
            if (i > first)
                json += ",";
            const std::string id = std::to_string(i);
            json += record(id.c_str(), midnight - (i / 11 + 1) * 86400,
                           i == 109 ? "0.3" : "0.01");
        }
        json += "]";
        testResponses.push_back({200, json,
            {{"Link", page == 0
                ? "<https://io.adafruit.com/data?before=daily2>;rel=\"next\""
                : "<https://io.adafruit.com/data>"}}});
    }
    manager.processNumericHistory();
    check(!manager.getNumericHistory(result, status),
          "do not publish incomplete daily history");
    manager.processNumericHistory();
    check(manager.getNumericHistory(result, status) &&
          status.state == NumericHistoryState::Ready &&
          result.startUtc == midnight - 14 * 86400 && result.endUtc == midnight &&
          result.sampleCount == 154 && result.buckets.size() == 14,
          "paginate whole daily date range beyond 140 records");
    check(result.buckets[4].value(HistoryAggregation::Maximum) == 0.3 &&
          result.buckets.front().count == 11 && result.buckets.back().count == 11,
          "largest same-date amount survives page boundary");
    check(testUrls[dailyUrl].find("T00%3A00%3A00Z") != std::string::npos &&
          testUrls[dailyUrl + 1].find("&before=daily2") != std::string::npos,
          "daily requests use UTC midnight end and pagination");
    NumericHistoryRequest rollingDaily = daily;
    rollingDaily.window = HistoryWindow::Rolling;
    check(manager.requestNumericHistory("omp-totprec", rollingDaily) &&
          !manager.getNumericHistory(result, status),
          "changing calendar alignment resets the previous result");
    NumericHistoryRequest mixedWindows[2] = {daily, rollingDaily};
    check(!manager.requestNumericHistory(windFeeds, mixedWindows, 2),
          "reject series with different calendar alignments");

    const char *temperatureFeeds[] = {"omp-mintemp", "omp-maxtemp"};
    NumericHistoryRequest temperatureRequests[] = {daily, daily};
    temperatureRequests[0].aggregation = HistoryAggregation::Minimum;
    check(manager.requestNumericHistory(temperatureFeeds, temperatureRequests, 2),
          "daily temperature low/high feeds support a shared completed-day window");
    testMillis += 60001;
    testResponses.push_back({200, "[" + record("lo1", midnight - 86400, "-5") + "," +
        record("lo2", midnight - 86400, "-8") + "," +
        record("lo3", midnight - 3 * 86400, "40") + "]",
        {{"Link", "<https://io.adafruit.com/data>"}}});
    testResponses.push_back({200, "[" + record("hi1", midnight - 86400, "10") + "," +
        record("hi2", midnight - 86400, "12") + "," +
        record("hi3", midnight - 2 * 86400, "50") + "]",
        {{"Link", "<https://io.adafruit.com/data>"}}});
    manager.processNumericHistory();
    NumericHistoryResult temperatureResults[2];
    check(!manager.getNumericHistory(temperatureResults, 2, status),
          "daily temperatures do not publish low without high");
    manager.processNumericHistory();
    check(manager.getNumericHistory(temperatureResults, 2, status) &&
          status.state == NumericHistoryState::Ready &&
          temperatureResults[0].startUtc == midnight - 14 * 86400 &&
          temperatureResults[0].endUtc == temperatureResults[1].endUtc &&
          temperatureResults[0].buckets.size() == 14 &&
          temperatureResults[1].buckets.size() == 14,
          "daily low/high histories publish together on matching date boundaries");
    check(temperatureResults[0].buckets[13].value(HistoryAggregation::Minimum) == -8 &&
          temperatureResults[1].buckets[13].value(HistoryAggregation::Maximum) == 12,
          "duplicate daily records use lowest low and highest high, not averages");
    check(temperatureResults[0].buckets[12].count == 0 &&
          temperatureResults[1].buckets[11].count == 0 &&
          temperatureResults[0].buckets[0].count == 0,
          "unpaired and missing dates stay missing rather than becoming zero");
    const char *pageFeeds[] = {"pages.p01-temp"};
    const int pageFeed = manager.findFeed(pageFeeds[0]);
    check(pageFeed >= 0 && manager.setActiveFeeds(pageFeeds, 1),
          "single temperature-page feed is registered and can be activated");
    for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
        check(manager._feedCache[i].active == (static_cast<int>(i) == pageFeed),
              "temperature-page subscription activates only its bundled feed");
    check(AIO_FEEDS[pageFeed].refreshPolicy == AdafruitIORefreshPolicy::PagePeriodic &&
          AIO_FEEDS[pageFeed].refreshIntervalMinutes == 1 &&
          AIO_FEEDS[pageFeed].mayExceed45Chars,
          "temperature snapshot polls every minute and supports long values");
    const char *snapshot = "[71.775, 70.75, 68.4, 63.349999999999994, 78.1, 75.5]";
    values.clear();
    testResponses.push_back({200, std::string("{\"value\":\"") + snapshot + "\"}", {}});
    check(manager.fetchLatestValues(static_cast<size_t>(pageFeed), 1, values,
                                    httpStatus, retryAfterMs) &&
          values.size() == 1 && values[0] == String(snapshot),
          "latest-value API preserves the entire JSON array string");
    check(testUrls.back().find("/feeds/pages.p01-temp/data/last") != std::string::npos,
          "temperature snapshot uses the single new feed endpoint");
    const char *hourlyFeeds[] = {"pages.temp-line"};
    const int hourlyFeed = manager.findFeed(hourlyFeeds[0]);
    check(hourlyFeed >= 0 && manager.setActiveFeeds(hourlyFeeds, 1),
          "hourly temperature snapshot feed is registered and activates");
    for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
        check(manager._feedCache[i].active == (static_cast<int>(i) == hourlyFeed),
              "hourly temperature subscription activates only pages.temp-line");
    check(AIO_FEEDS[hourlyFeed].type == AdafruitIOValueType::LongText &&
          AIO_FEEDS[hourlyFeed].mayExceed45Chars &&
          AIO_FEEDS[hourlyFeed].refreshPolicy == AdafruitIORefreshPolicy::PagePeriodic &&
          AIO_FEEDS[hourlyFeed].refreshIntervalMinutes == 1,
          "hourly snapshot supports long JSON and refreshes once per minute");
    const char *hourlySnapshot = "[{\"ts\":\"2026110410\",\"ftemp\":63.6}]";
    values.clear();
    testResponses.push_back({200,
        "{\"value\":\"[{\\\"ts\\\":\\\"2026110410\\\",\\\"ftemp\\\":63.6}]\"}", {}});
    check(manager.fetchLatestValues(static_cast<size_t>(hourlyFeed), 1, values,
                                    httpStatus, retryAfterMs) &&
          values.size() == 1 && values[0] == String(hourlySnapshot),
          "latest-value API preserves escaped hourly objects as complete JSON");
    check(testUrls.back().find("/feeds/pages.temp-line/data/last") != std::string::npos,
          "hourly history fetches only the latest snapshot endpoint");
    manager.publishLatestValues(static_cast<size_t>(hourlyFeed), 1, values, true);
    String copied;
    check(manager.getFeedValue("pages.temp-line", copied) && copied == String(hourlySnapshot),
          "latest snapshot is moved into the active page cache");
    uint32_t firstRevision = 0;
    check(manager.getFeedValueRevision("pages.temp-line", firstRevision),
          "snapshot exposes its content revision without copying JSON");
    values = {String(hourlySnapshot)};
    ++testMillis;
    manager.publishLatestValues(static_cast<size_t>(hourlyFeed), 1, values, true);
    uint32_t unchangedRevision = 0;
    check(manager.getFeedValueRevision("pages.temp-line", unchangedRevision) &&
          unchangedRevision == firstRevision, "unchanged HTTP polls do not change content revision");
    String::copyLimit() = 0;
    check(!manager.getFeedValue("pages.temp-line", copied),
          "failed Arduino String copy is an explicit failure, not successful EmptyInput");
    String::copyLimit() = SIZE_MAX;

    for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
    {
        auto &entry = manager._feedCache[i];
        entry.attempted = true;
        entry.failed = false;
        entry.lastAttempt = testMillis;
    }
    check(manager.setActiveFeeds(nullptr, 0), "leave all page feeds");
    size_t dueCount = 0;
    check(manager.findDueFeed(testMillis, dueCount) == -1,
          "inactive page snapshots are not downloaded in the background");
    check(!manager.getFeedValue("pages.temp-line", copied) &&
          manager._feedCache[hourlyFeed].value.isEmpty() &&
          manager._feedCache[hourlyFeed].value.retainedHeapBytes() == 0,
          "leaving history evicts its large cached JSON");
    const int globalFeed = manager.findFeed("feed-avg");
    manager._feedCache[globalFeed].attempted = false;
    check(manager.findDueFeed(testMillis, dueCount) == globalFeed,
          "existing global periodic feeds still refresh without an active page");
    manager._feedCache[globalFeed].attempted = true;
    const char *windSnapshotFeed[] = {"pages.wind-line"};
    const int windSnapshotIndex = manager.findFeed(windSnapshotFeed[0]);
    check(manager.setActiveFeeds(windSnapshotFeed, 1) &&
          manager.findDueFeed(testMillis, dueCount) == windSnapshotIndex,
          "entering combined history schedules an immediate fetch");
    values = {String("[{\"ts\":\"2026110500\",\"speed\":4,\"gust\":7}]")};
    manager.publishLatestValues(static_cast<size_t>(windSnapshotIndex), 1, values, true);
    check(manager.findDueFeed(testMillis + 59999, dueCount) == -1,
          "active page snapshot waits the full minute between polls");
    // Keep global feeds fresh to isolate page scheduling at its minute boundary.
    for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
        if (AIO_FEEDS[i].refreshPolicy == AdafruitIORefreshPolicy::Periodic)
            manager._feedCache[i].lastAttempt = testMillis + 60000;
    check(manager.findDueFeed(testMillis + 60000, dueCount) == windSnapshotIndex,
          "active combined snapshot is periodically refreshed");
    check(manager.setActiveFeeds(pageFeeds, 1), "navigate away during wind HTTP request");
    values = {String("late wind response")};
    manager.publishLatestValues(static_cast<size_t>(windSnapshotIndex), 1, values, true);
    check(!manager._feedCache[windSnapshotIndex].hasValue &&
          manager._feedCache[windSnapshotIndex].value.isEmpty(),
          "in-flight response cannot repopulate an inactive snapshot cache");
    const std::string largeValue(39265, 'x');
    for (size_t turn = 0; turn < 30; ++turn)
    {
        const char *const *selected = turn % 2 ? hourlyFeeds : windSnapshotFeed;
        check(manager.setActiveFeeds(selected, 1), "repeat navigation between large snapshots");
        const int index = manager.findFeed(selected[0]);
        values = {String(largeValue)};
        manager.publishLatestValues(static_cast<size_t>(index), 1, values, true);
        size_t retained = 0;
        for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
            if (AIO_FEEDS[i].refreshPolicy == AdafruitIORefreshPolicy::PagePeriodic)
                retained += manager._feedCache[i].value.retainedHeapBytes();
        check(retained == manager._feedCache[index].value.retainedHeapBytes() &&
              retained >= largeValue.size(),
              "repeated navigation retains allocated storage for only the active snapshot");
    }
    check(manager.setActiveFeeds(nullptr, 0), "leave final large snapshot");
    for (size_t i = 0; i < AIO_FEED_COUNT; ++i)
        if (AIO_FEEDS[i].refreshPolicy == AdafruitIORefreshPolicy::PagePeriodic)
            check(manager._feedCache[i].value.retainedHeapBytes() == 0,
                  "no page String allocation remains after leaving all pages");
    check(testResponses.empty(), "all HTTP fixtures consumed");
    testActiveFeedPriority();
    std::printf("PASS: %zu history manager checks\n", checks);
    return 0;
}
