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
/* The settings of a Discord server: their keys in the settings store, and how
 * their values are written */
export module guild_settings;

import std;

/* The channels where spoilers are fine, and categories of such channels */
export constexpr std::string_view spoiler_channels_key = "spoiler_channels";

export using channel_set = std::set<std::uint64_t>;

/* As decimal IDs with commas */
export std::string
format_channels(const channel_set& channels)
{
    std::string text;
    for (const auto id : channels) {
        if (!text.empty()) {
            text += ',';
        }
        text += std::to_string(id);
    }
    return text;
}

/* The reverse. What isn't an ID is left out. */
export channel_set
parse_channels(std::string_view text)
{
    channel_set channels;
    for (const auto part : std::views::split(text, ',')) {
        const std::string_view digits{part.begin(), part.end()};
        std::uint64_t id = 0;
        const auto end = digits.data() + digits.size();
        const auto [stopped, error] = std::from_chars(digits.data(), end, id);
        if (error == std::errc{} && stopped == end && id != 0) {
            channels.insert(id);
        }
    }
    return channels;
}
