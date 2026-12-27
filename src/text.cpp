/*
    Songbot: Hatsune Miku Concert Database for Discord
    Copyright (C) 2025  Andrew Potter

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

module text;

import std;
import uni_algo;

namespace {
    std::generator<char> escape_markdown_gen(std::string_view input, bool linktext = false) {
        if (linktext) {
            /* Backslash escaping doesn't work in Discord link text [...].
               Replace * with fullwidth ＊ (U+FF0A); yield everything else as-is. */
            for (char c : input) {
                if (c == '*') {
                    for (char b : std::string_view{"＊"}) co_yield b;
                } else {
                    co_yield c;
                }
            }
            co_return;
        }
        for (char c : input) {
            switch (c) {
                case '*':
                case '`':
                case '_':
                case '~':
                case '#':
                case '-':
                case '[':
                case ']':
                case '(':
                case ')':
                case '|':
                case '>':
                case '\\':
//            case '+':
//            case '.':
//            case '!':*/
                    co_yield '\\';
                    break;
                default:
                    break;
            }
            co_yield c;
        }
    }
}

namespace text
{
    std::string to_search_text(std::string_view s) {
        return una::norm::to_unaccent_utf8(to_nfkc_casefold(s));
    }

    std::string escape_markdown(std::string_view input, bool linktext) {
        return escape_markdown_gen(input, linktext) | std::ranges::to<std::string>();
    }
}
