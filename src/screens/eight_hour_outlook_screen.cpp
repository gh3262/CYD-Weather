#include "app.h"

#include "adafruitio/adafruitio_manager.h"
#include "screens/text_block_page.h"

static const char *const OUTLOOK_FEED_KEYS[] = {"pages.om-weatherdesc"};

static String outlookFeedValue;
static String outlookText;

static String formatOutlookFeed(const String &feedValue)
{
    String result;
    String field;
    bool quoted = false;
    bool firstField = true;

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
            field.trim();
            if (!firstField)
                result += '\n';
            result += field;
            field = "";
            firstField = false;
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
        "8 Hour Outlook",
        CYD_NAVY,
        outlookText.c_str(),
        TextTableColor::White,
        0,
        enterDetailsScreen,
        {nullptr, nullptr},
        {nullptr, nullptr},
        nullptr,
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

    outlookFeedValue = readOutlookFeed();
    outlookText = outlookFeedValue == "Loading..."
        ? outlookFeedValue
        : formatOutlookFeed(outlookFeedValue);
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

    outlookFeedValue = feedValue;
    outlookText = outlookFeedValue == "Loading..."
        ? outlookFeedValue
        : formatOutlookFeed(outlookFeedValue);
    drawOutlookPage();
}
