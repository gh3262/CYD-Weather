#ifndef HISTORIC_TEMPS_PAGE_H
#define HISTORIC_TEMPS_PAGE_H

#include <cstddef>

// Parsed pages.p08-hist payload: a quoted page title followed by a quoted
// text block, for example:
//   "Historic Temps 11-28","Average historic temperature: 46 F
//    - Average temperature today: 47 F"
// The text keeps its embedded line breaks for the shared text-block page.
struct HistoricTempsPage
{
    char title[48];
    char text[768];
};

inline bool historicTempsIsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Reads one double-quoted field; a doubled quote ("") is one literal quote.
inline const char *historicTempsReadField(const char *&cursor,
                                          char *out, size_t outSize)
{
    while (historicTempsIsSpace(*cursor))
        ++cursor;
    if (*cursor != '"')
        return "expected a quoted field";
    ++cursor;

    size_t length = 0;
    while (*cursor)
    {
        if (*cursor == '"')
        {
            if (cursor[1] != '"')
            {
                ++cursor;
                out[length] = '\0';
                return nullptr;
            }
            ++cursor;  // keep one quote of the doubled pair
        }
        if (length + 1 >= outSize)
            return "field is too long";
        out[length++] = *cursor++;
    }
    return "unterminated quoted field";
}

// Returns nullptr on success or a description of the first error. The page is
// only updated when the whole payload is valid.
inline const char *parseHistoricTempsPage(const char *payload,
                                          HistoricTempsPage &page)
{
    if (!payload)
        return "missing payload";

    HistoricTempsPage parsed = {};
    const char *cursor = payload;
    const char *error =
        historicTempsReadField(cursor, parsed.title, sizeof(parsed.title));
    if (error)
        return error;

    while (historicTempsIsSpace(*cursor))
        ++cursor;
    if (*cursor != ',')
        return "expected a comma between title and text";
    ++cursor;

    error = historicTempsReadField(cursor, parsed.text, sizeof(parsed.text));
    if (error)
        return error;

    while (historicTempsIsSpace(*cursor))
        ++cursor;
    if (*cursor)
        return "unexpected content after the text field";

    if (!parsed.title[0])
        return "empty page title";
    if (!parsed.text[0])
        return "empty page text";

    page = parsed;
    return nullptr;
}

#endif
