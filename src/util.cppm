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

export module util;

import std;
import songbot.errors;

export namespace util
{
    std::expected<std::chrono::year_month_day, std::error_code>
    parse_lvchart_sheetname(std::string_view sheetname)
    {
        // "sheetName": "2024_7_4" — the "day" field is actually a week number.
        std::stringstream ss{std::string(sheetname)};
        std::chrono::year_month_day ymd{};
        if (!std::chrono::from_stream(ss, "%Y_%m_%d", ymd))
            return std::unexpected(make_error_code(songbot_error::lvchart_week_parse_error));
        return ymd;
    }
}
