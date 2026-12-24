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

#ifndef CONFIG_H
#define CONFIG_H

#include "common.h"
#include "themes.h"
#include <memory>
#include <string>
#include <table_cfg.h>
#include <utility>
#include <vector>

class PktParserCfg;

class ConfigData
{
    Themes m_themes;
    uint32_t m_selectedThemeIndex;

  public:
    ConfigData();
    ConfigData(const ConfigData &) = delete;
    ConfigData &operator=(const ConfigData &) = delete;
    ConfigData(ConfigData &&) noexcept = default;
    ConfigData &operator=(ConfigData &&) noexcept = default;

    // PktDefs PacketDefs;

    std::vector<std::unique_ptr<TableConfig>> Tables;

    void Swap(ConfigData &other) noexcept
    {
        Tables.swap(other.Tables);
        std::swap(m_themes, other.m_themes);
        std::swap(m_selectedThemeIndex, other.m_selectedThemeIndex);
    }

    void CopyAppearanceFrom(const ConfigData &other)
    {
        m_themes = other.m_themes;
        m_selectedThemeIndex = other.m_selectedThemeIndex;
    }

    Status_t LoadFromXmlFile(const std::string &filePath);
    Status_t SaveToXmlFile(const std::string &filePath);

    Status_t LoadTablesFromXmlFile(const std::string &filePath);

    // Verify that every view data field/regex resolves to a loaded parser
    // field, stats field, or built-in synthetic field.
    Status_t ValidateViewFields(const PktParserCfg *pParserCfg) const;

    uint8_t GetThemeColor(ThemeColor c) const
    {
        return GetSelectedTheme().colors[c];
    }

    const Theme &GetSelectedTheme() const
    {
        return m_themes.GetByIndex(m_selectedThemeIndex);
    }

    Themes &GetThemes()
    {
        return m_themes;
    }

    const Themes &GetThemes() const
    {
        return m_themes;
    }

    std::string GetSelectedThemeName() const
    {
        return GetSelectedTheme().name;
    }

    uint32_t GetSelectedThemeIndex() const
    {
        return m_selectedThemeIndex;
    }

    void SetSelectedThemeIndex(uint32_t idx)
    {
        if (idx < m_themes.GetCount())
        {
            m_selectedThemeIndex = idx;
        }
    }
};

#endif
