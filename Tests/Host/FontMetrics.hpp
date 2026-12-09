/**
 * @file    FontMetrics.hpp
 * @brief   Text widths from the app's own LVGL font files, for the host tests.
 *
 * Tests that check a line fits the screen read the glyph widths straight from
 * the font file the watch uses, so "fits" means what the screen will draw,
 * not a character count.
 *
 * BCKYRD's big number faces (SemiBold 40 and 60) keep a few
 * letters in a second range with gaps, so every range is read here and a
 * character is looked up by its own code. A character the face lacks fails
 * the test rather than being measured as some other glyph.
 */

#ifndef BCKYRD_FONT_METRICS_HPP
#define BCKYRD_FONT_METRICS_HPP

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

/// Glyph metrics from one of the app's LVGL font files (no kerning: the
/// app's fonts are converted without it).
struct FontMetrics {
    struct Glyph { int adv16 = 0; int boxW = 0; int ofsX = 0; };
    std::string        name;
    int                firstChar = 0;
    std::vector<Glyph> glyphs;     // glyph id 0 is reserved
    std::map<int, int> glyphIds;   // character code -> glyph id

    static FontMetrics load(const std::string& name)
    {
        FontMetrics f;
        f.name = name;
        std::ifstream in(std::string(BCKYRD_FONT_DIR) + "/" + name + ".c");
        EXPECT_TRUE(in.good()) << name;
        std::stringstream buf;
        buf << in.rdbuf();
        const std::string text = buf.str();

        const std::regex glyph(R"(\.adv_w = (\d+), \.box_w = (\d+), \.box_h = \d+, \.ofs_x = (-?\d+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), glyph); it != std::sregex_iterator(); ++it) {
            f.glyphs.push_back({ std::stoi((*it)[1]), std::stoi((*it)[2]), std::stoi((*it)[3]) });
        }

        // The ranges' lists: "unicode_list_1[] = { 0x0, 0xc, ... }" (sparse
        // ranges) and "glyph_id_ofs_list_1[] = { 0, 0, 1, ... }" (full ones).
        std::map<std::string, std::vector<int>> lists;
        const std::regex list(R"(static const uint(?:8|16)_t ((?:unicode|glyph_id_ofs)_list_\d+)\[\] = \{([^}]*)\})");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), list); it != std::sregex_iterator(); ++it) {
            std::vector<int>& offsets = lists[(*it)[1]];
            const std::string body = (*it)[2];
            const std::regex number(R"(0x[0-9a-fA-F]+|\d+)");
            for (auto n = std::sregex_iterator(body.begin(), body.end(), number); n != std::sregex_iterator(); ++n) {
                offsets.push_back(std::stoi((*n)[0], nullptr, 0));
            }
        }

        // The ranges themselves, in order.
        const std::regex cmap(R"(\.range_start = (\d+), \.range_length = (\d+), \.glyph_id_start = (\d+),\s*)"
                              R"(\.unicode_list = (\w+), \.glyph_id_ofs_list = (\w+), \.list_length = (\d+), )"
                              R"(\.type = (\w+))");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), cmap); it != std::sregex_iterator(); ++it) {
            const int         start  = std::stoi((*it)[1]);
            const int         length = std::stoi((*it)[2]);
            const int         first  = std::stoi((*it)[3]);
            const std::string type   = (*it)[7];
            if (f.glyphIds.empty()) {
                f.firstChar = start;
            }
            if (type == "LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY") {
                for (int i = 0; i < length; ++i) {
                    f.glyphIds[start + i] = first + i;
                }
            } else if (type == "LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL") {
                // As LVGL reads it (lv_font_fmt_txt.c): an offset of 0 past
                // the first character means the face has no such glyph.
                const std::vector<int>& offsets = lists[(*it)[5]];
                for (size_t i = 0; i < offsets.size(); ++i) {
                    if (offsets[i] != 0 || i == 0) {
                        f.glyphIds[start + static_cast<int>(i)] = first + offsets[i];
                    }
                }
            } else if (type == "LV_FONT_FMT_TXT_CMAP_SPARSE_TINY") {
                const std::vector<int>& offsets = lists[(*it)[4]];
                for (size_t i = 0; i < offsets.size(); ++i) {
                    f.glyphIds[start + offsets[i]] = first + static_cast<int>(i);
                }
            } else {
                ADD_FAILURE() << name << ": character map type " << type << " is not read here";
            }
        }
        return f;
    }

    /// True if the face has a glyph for @p c.
    bool has(char c) const
    {
        const auto it = glyphIds.find(static_cast<unsigned char>(c));
        return it != glyphIds.end() && static_cast<size_t>(it->second) < glyphs.size();
    }

    /// Width in pixels as LVGL lays the text out, taken to the right edge of
    /// the last glyph's ink when that runs past its advance. @p letterSpace
    /// is added after every character but the last, as LVGL does.
    int width(const char* text, int letterSpace = 0) const
    {
        int x = 0, right = 0;
        for (const char* c = text; *c != '\0'; ++c) {
            if (!has(*c)) {
                ADD_FAILURE() << name << ": no glyph for '" << *c << "' in \"" << text << "\"";
                continue;
            }
            const Glyph& g = glyphs[static_cast<size_t>(glyphIds.at(static_cast<unsigned char>(*c)))];
            right = std::max(right, x + g.ofsX + g.boxW);
            x += (g.adv16 + 8) >> 4;   // LVGL rounds the 1/16 px advance
            if (c[1] != '\0') {
                x += letterSpace;
            }
        }
        return std::max(x, right);
    }
};

#endif // BCKYRD_FONT_METRICS_HPP
