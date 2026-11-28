#include "app.h"

#include "adafruitio/adafruitio_manager.h"
#include "screens/historic_temps_page.h"
#include "screens/text_block_page.h"

static const char *const HISTORIC_TEMPS_FEED_KEYS[] = {"pages.p08-hist"};

static HistoricTempsPage historicTemps;
static bool historicTempsValid = false;
static String lastHistoricPayload;
static size_t historicFirstLine = 0;
static size_t historicLineCount = 0;
static bool historicScrollable = false;

static void showMoreHistoricTemps();

static TextBlockPage historicTempsPage()
{
    TextBlockPage page = {
        historicTempsValid ? historicTemps.title : "Historic Temps",
        CYD_NAVY,
        historicTempsValid ? historicTemps.text : "Loading...",
        TextTableColor::White,
        historicFirstLine,
        enterSnapshotScreen,
        {nullptr, nullptr},
        {nullptr, nullptr},
        historicScrollable ? showMoreHistoricTemps : nullptr,
    };
    return page;
}

// True when a new payload was parsed; invalid payloads keep the last page.
static bool readHistoricTemps()
{
    String payload;
    if (!adafruitIOManager.getFeedValue(HISTORIC_TEMPS_FEED_KEYS[0], payload))
        return false;
    if (payload == lastHistoricPayload)
        return false;
    lastHistoricPayload = payload;

    const char *error = parseHistoricTempsPage(payload.c_str(), historicTemps);
    if (error)
    {
        Serial.printf("Historic temps: invalid pages.p08-hist: %s.\n", error);
        return false;
    }
    historicTempsValid = true;
    return true;
}

static void drawHistoricTempsPage()
{
    historicFirstLine = 0;
    drawTextBlockPage(historicTempsPage(), &historicLineCount);

    // The page-down tap target only exists when the text overflows.
    const bool scrollable = historicLineCount > TEXT_BLOCK_VISIBLE_LINES;
    if (scrollable != historicScrollable)
    {
        historicScrollable = scrollable;
        drawTextBlockPage(historicTempsPage(), &historicLineCount);
    }
}

// Pages down, keeping one line of context, and wraps back to the top.
static void showMoreHistoricTemps()
{
    const size_t step = TEXT_BLOCK_VISIBLE_LINES - 1;
    historicFirstLine =
        historicFirstLine + TEXT_BLOCK_VISIBLE_LINES < historicLineCount
            ? historicFirstLine + step
            : 0;
    refreshTextBlockPageText(historicTempsPage(), &historicLineCount);
}

void drawHistoricTempsScreen()
{
    if (!adafruitIOManager.setActiveFeeds(
            HISTORIC_TEMPS_FEED_KEYS,
            sizeof(HISTORIC_TEMPS_FEED_KEYS) / sizeof(HISTORIC_TEMPS_FEED_KEYS[0])))
    {
        Serial.println("Historic temps: could not activate pages.p08-hist.");
    }
    readHistoricTemps();
    historicScrollable = false;
    drawHistoricTempsPage();
}

void enterHistoricTempsScreen()
{
    state.currentScreen = SCREEN_HISTORIC_TEMPS;
    drawCurrentScreen();
}

void handleHistoricTempsTouch(int x, int y)
{
    handleTextBlockPageTouch(historicTempsPage(), x, y);
}

void refreshHistoricTempsResults()
{
    if (readHistoricTemps())
        drawHistoricTempsPage();
}
