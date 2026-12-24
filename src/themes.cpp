/*
The MIT License (MIT)

Copyright (c) 2023 David Verbree

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "themes.h"
#include "colors.h"
#include "draw_common.h"
#include "theme.h"

#define THEME_PRESET_COUNT 3

static const Theme g_presets[THEME_PRESET_COUNT] = {
    {"modearcroot", //        name
        {
            COLOR_BLACK,         // primaryBgColor

            COLOR_BLACK,         // menuFgColor
            COLOR_WHITE,         // menuBgColor

            COLOR_GREEN,         // statusEnableFgColor
            COLOR_RED,           // statusDisableFgColor

            COLOR_BRIGHT_YELLOW, // menuSelectedFgColor
            COLOR_RED,           // menuSelectedBgColor

            COLOR_BRIGHT_WHITE,  // selectedFgColor
            COLOR_RED,           // selectedBgColor

            COLOR_WHITE,         // statusFgColor
            COLOR_BLACK,         // statusBgColor
            COLOR_YELLOW,        // headerFgColor
            COLOR_BRIGHT_WHITE,  // normalFgColor
            COLOR_BRIGHT_RED,    // errorFgColor
            COLOR_WHITE,         // oldFgColor
            COLOR_BRIGHT_YELLOW, // highlightedFgColor
            COLOR_BRIGHT_GREEN,  // activeFgColor
            COLOR_BRIGHT_RED     // inactiveFgColor
        }},
    {"midnightcommander", //           name
        {
            COLOR_BLUE,          // primaryBgColor

            COLOR_BRIGHT_WHITE,  // menuFgColor
            COLOR_CYAN,          // menuBgColor

            COLOR_BRIGHT_GREEN,  // statusEnableFgColor
            COLOR_BRIGHT_RED,    // statusDisableFgColor

            COLOR_BRIGHT_WHITE,  // menuSelectedFgColor
            COLOR_BLACK,         // menuSelectedBgColor

            COLOR_BLACK,         // selectedFgColor
            COLOR_CYAN,          // selectedBgColor

            COLOR_BRIGHT_WHITE,  // statusFgColor
            COLOR_CYAN,          // statusBgColor
            COLOR_WHITE,         // headerFgColor
            COLOR_BRIGHT_WHITE,  // normalFgColor
            COLOR_BRIGHT_RED,    // errorFgColor
            COLOR_WHITE,         // oldFgColor
            COLOR_BRIGHT_YELLOW, // highlightedFgColor
            COLOR_BRIGHT_GREEN,  // activeFgColor
            COLOR_BRIGHT_RED     // inactiveFgColor
        }},
    {"dark",                     // name
        {
            COLOR_BLACK,         // primaryBgColor

            COLOR_BLACK,         // menuFgColor
            COLOR_WHITE,         // menuBgColor

            COLOR_GREEN,         // statusEnableFgColor
            COLOR_RED,           // statusDisableFgColor

            COLOR_BLACK,         // menuSelectedFgColor
            COLOR_CYAN,          // menuSelectedBgColor

            COLOR_BLACK,         // selectedFgColor
            COLOR_CYAN,          // selectedBgColor

            COLOR_BLACK,         // statusFgColor
            COLOR_WHITE,         // statusBgColor
            COLOR_WHITE,         // headerFgColor
            COLOR_BRIGHT_WHITE,  // normalFgColor
            COLOR_BRIGHT_RED,    // errorFgColor
            COLOR_WHITE,         // oldFgColor
            COLOR_BRIGHT_YELLOW, // highlightedFgColor
            COLOR_BRIGHT_GREEN,  // activeFgColor
            COLOR_BRIGHT_RED     // inactiveFgColor
        }},
};

Themes::Themes()
{
    for (int i = 0; i < THEME_PRESET_COUNT; i++)
    {
        AddOrReplace(g_presets[i]);
    }
}

uint32_t Themes::NameToIndex(const std::string &name) const
{
    for (uint32_t i = 0; i < GetCount(); i++)
    {
        if (GetByIndex(i).name == name)
        {
            return i;
        }
    }
    return 0;
}

Theme &Themes::GetByIndex(uint32_t idx)
{
    return m_themes[idx];
}

const Theme &Themes::GetByIndex(uint32_t idx) const
{
    return m_themes[idx];
}

Theme &Themes::GetByName(const std::string &name)
{
    uint32_t idx = NameToIndex(name);
    return m_themes[idx];
}

uint32_t Themes::GetCount() const
{
    return m_themes.size();
}

void Themes::AddOrReplace(Theme theme)
{
    for (uint32_t i = 0; i < m_themes.size(); i++)
    {
        if (m_themes[i].name == theme.name)
        {
            m_themes[i] = theme;
            return;
        }
    }

    m_themes.push_back(theme);
}