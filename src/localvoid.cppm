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

/* The weekly charts of lvchart.com. src/gen/ has the data. */
export module localvoid;

import std;

export namespace localvoid {

struct ymw_t {
    int y;
    unsigned m;
    unsigned w;
};

struct localvoid_data {
  std::uint64_t vocadb_id;
  std::uint16_t peak_rank;
  std::uint16_t weeks;

  ymw_t ymw;
};

/* The charts' JSON, oldest first */
extern const std::span<const std::u8string_view> charts;
/* Each charted song's best week, by VocaDB id */
extern const std::span<const localvoid_data> localvoid_ranks;

/* "2024_7_4" is the 4th week of July 2024: the day field is the week. */
std::expected<std::chrono::year_month_day, std::error_code>
parse_lvchart_sheetname(std::string_view sheetname);

}
