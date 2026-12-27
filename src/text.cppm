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

/* Unicode and Discord markdown helpers for strings */
export module text;

import std;
import uni_algo;

export namespace text
{
    constexpr auto
    to_nfkc_casefold(std::string_view s) noexcept
    {
        return una::cases::to_casefold_utf8(una::norm::to_nfkc_utf8(s));
    }

    /* For comparing in a search: also without accents, so that "dusseldorf" is the
     * same as "Düsseldorf" */
    std::string to_search_text(std::string_view s);

    /* linktext is for the [...] part of a link, where Discord ignores backslashes */
    std::string escape_markdown(std::string_view input, bool linktext = false);
}
