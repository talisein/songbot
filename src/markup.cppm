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

/* How a song reads in Discord */
export module markup;

import std;
import songs;

/* The singers as emoji */
export void song_singer_emoji(std::ostream& os, const Song& song);

/* One emoji for each singer in it */
export [[nodiscard]] std::string singer_to_emoji(Singer singer);

/* A markdown line about the song. {:e} spells the singers out instead of using
 * emoji. */
template <>
struct std::formatter<Song> {
private:
    bool no_emoji = false;
public:
    constexpr auto parse(std::format_parse_context& ctx) {
        auto it = ctx.begin();
        if (it != ctx.end() && *it == 'e') {
            no_emoji = true;
            ++it;
        }
        return it;
    }

    std::format_context::iterator format(const Song& song, std::format_context& ctx) const;
};

export constexpr std::size_t AUTOCOMPLETE_CHOICE_NAME_MAX_LENGTH = 100;

/* "name by producer", shortened to AUTOCOMPLETE_CHOICE_NAME_MAX_LENGTH bytes */
export [[nodiscard]]
std::string get_autocomplete_text_for_song(const Song& song);
