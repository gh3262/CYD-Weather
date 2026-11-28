#include "screens/historic_temps_page.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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

int main()
{
    const char *supplied =
        "\"Historic Temps 11-28\",\"Average historic temperature: 46 F\n"
        " - Average temperature today: 47 F\n"
        "  > 0.6 F degrees warmer than average\n"
        "Record high: 72 F (1998)\n"
        " - Maximum temperature today: 59 F\n"
        "Record low: 25 F (2013)\n"
        " - Minimum temperature today: 36 F\"";

    HistoricTempsPage page = {};
    check(!parseHistoricTempsPage(supplied, page), "parse the supplied feed payload");
    check(std::strcmp(page.title, "Historic Temps 11-28") == 0,
          "first field becomes the page title");
    check(std::strncmp(page.text, "Average historic temperature: 46 F\n", 35) == 0,
          "text starts with the first body line");
    check(std::strstr(page.text, "\nRecord high: 72 F (1998)\n") != nullptr,
          "embedded line breaks are preserved");
    check(std::strstr(page.text, " - Minimum temperature today: 36 F") != nullptr &&
              page.text[std::strlen(page.text) - 1] == 'F',
          "text ends at the closing quote");

    check(!parseHistoricTempsPage("  \"T\" ,\n \"Body\"  \n", page) &&
              std::strcmp(page.title, "T") == 0 && std::strcmp(page.text, "Body") == 0,
          "whitespace and newlines around the fields are tolerated");

    check(!parseHistoricTempsPage("\"A \"\"quoted\"\" title\",\"He said \"\"hi\"\"\"", page) &&
              std::strcmp(page.title, "A \"quoted\" title") == 0 &&
              std::strcmp(page.text, "He said \"hi\"") == 0,
          "doubled quotes decode to literal quotes");

    const std::string longTitle = "\"" + std::string(48, 'x') + "\",\"Body\"";
    const std::string longText = "\"T\",\"" + std::string(768, 'y') + "\"";
    const char *const invalidPayloads[] = {
        "",
        "plain text",
        "\"Only a title\"",
        "\"Unterminated",
        "\"Title\",\"Unterminated",
        "\"Title\" \"Text\"",
        "\"Title\",\"Text\",\"Extra\"",
        "\"Title\",\"Text\" trailing",
        "\"\",\"Text\"",
        "\"Title\",\"\"",
        longTitle.c_str(),
        longText.c_str(),
        nullptr,
    };
    for (const char *invalid : invalidPayloads)
    {
        HistoricTempsPage previous = page;
        check(parseHistoricTempsPage(invalid, page) != nullptr,
              "invalid payload supplies an explicit error");
        check(std::strcmp(page.title, previous.title) == 0 &&
                  std::strcmp(page.text, previous.text) == 0,
              "invalid payload never partially replaces the page");
    }

    check(!parseHistoricTempsPage("\"New Title\",\"New text\"", page) &&
              std::strcmp(page.title, "New Title") == 0 &&
              std::strcmp(page.text, "New text") == 0,
          "valid update recovers after invalid payloads");

    const std::string maxTitle = "\"" + std::string(47, 'x') + "\",\"Body\"";
    check(!parseHistoricTempsPage(maxTitle.c_str(), page) &&
              std::strlen(page.title) == 47,
          "titles up to the buffer capacity are accepted");

    std::printf("PASS: %zu historic-temps page checks\n", checks);
    return 0;
}
