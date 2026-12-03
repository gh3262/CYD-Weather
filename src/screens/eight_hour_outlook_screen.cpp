#include "app.h"

#include "adafruitio/adafruitio_manager.h"
#include "screens/text_block_page.h"

static const char *const OUTLOOK_FEED_KEYS[] = {"pages.om-weatherdesc"};
static const size_t OUTLOOK_VISIBLE_ENTRIES = 8;

static String outlookFeedValue;
static String outlookText;
static size_t outlookCyanLines[OUTLOOK_VISIBLE_ENTRIES];
static size_t outlookCyanLineCount = 0;

static int outlookDayPart(const String &entry)
{
    String time = entry;
    const int separator = time.indexOf('-');
    if (separator >= 0)
        time = time.substring(0, separator);
    time.trim();
    time.toLowerCase();
    if (time.endsWith(" pm"))
        return 1;
    if (time.endsWith(" am"))
        return 0;
    return -1;
}

static void appendOutlookEntry(
    String &result, String &field, size_t cyanLines[],
    size_t &cyanLineCount, size_t &entryCount, int &previousDayPart)
{
    field.trim();
    String normalized = field;
    normalized.toLowerCase();
    if (field.isEmpty() || normalized == "null")
    {
        field = "";
        return;
    }

    if (entryCount >= OUTLOOK_VISIBLE_ENTRIES)
    {
        field = "";
        return;
    }

    const int dayPart = outlookDayPart(field);
    if (previousDayPart == 1 && dayPart == 0)
        cyanLines[cyanLineCount++] = entryCount;
    if (dayPart >= 0)
        previousDayPart = dayPart;

    if (!result.isEmpty())
        result += '\n';
    result += field;
    ++entryCount;
    field = "";
}

static String formatOutlookFeed(
    const String &feedValue, size_t cyanLines[], size_t &cyanLineCount)
{
    String result;
    String field;
    bool quoted = false;
    size_t entryCount = 0;
    int previousDayPart = -1;
    cyanLineCount = 0;

    for (size_t i = 0; i <= feedValue.length(); ++i)
    {
        const char current = i < feedValue.length() ? feedValue[i] : ',';
        if (current == '"')
        {
            if (quoted && i + 1 < feedValue.length() && feedValue[i + 1] == '"')
            {
                field += '"';
                ++i;
            }
            else
            {
                quoted = !quoted;
            }
        }
        else if (current == ',' && !quoted)
        {
            appendOutlookEntry(
                result, field, cyanLines, cyanLineCount,
                entryCount, previousDayPart);
        }
        else
        {
            field += current;
        }
    }

    return result;
}

static TextBlockPage outlookPage()
{
    TextBlockPage page = {
        "Weather Outlook",
        CYD_NAVY,
        outlookText.c_str(),
        TextTableColor::White,
        0,
        enterDetailsScreen,
        {nullptr, nullptr},
        {nullptr, nullptr},
        nullptr,
        outlookCyanLines,
        outlookCyanLineCount,
    };
    return page;
}

static String readOutlookFeed()
{
    String value;
    if (!adafruitIOManager.getFeedValue(OUTLOOK_FEED_KEYS[0], value))
        return "Loading...";
    return value;
}

static void setOutlookText(const String &feedValue)
{
    outlookFeedValue = feedValue;
    if (feedValue == "Loading...")
    {
        outlookText = feedValue;
        outlookCyanLineCount = 0;
        return;
    }

    outlookText = formatOutlookFeed(
        feedValue, outlookCyanLines, outlookCyanLineCount);
}

static void drawOutlookPage()
{
    drawTextBlockPage(outlookPage());
}

void drawEightHourOutlookScreen()
{
    if (!adafruitIOManager.setActiveFeeds(
            OUTLOOK_FEED_KEYS,
            sizeof(OUTLOOK_FEED_KEYS) / sizeof(OUTLOOK_FEED_KEYS[0])))
    {
        Serial.println("8 Hour Outlook: could not activate its Adafruit IO feed.");
    }

    setOutlookText(readOutlookFeed());
    drawOutlookPage();
}

void enterEightHourOutlookScreen()
{
    state.currentScreen = SCREEN_8_HOUR_OUTLOOK;
    drawCurrentScreen();
}

void handleEightHourOutlookTouch(int x, int y)
{
    handleTextBlockPageTouch(outlookPage(), x, y);
}

void refreshEightHourOutlookResults()
{
    const String feedValue = readOutlookFeed();
    if (feedValue == outlookFeedValue)
        return;

    setOutlookText(feedValue);
    drawOutlookPage();
}
