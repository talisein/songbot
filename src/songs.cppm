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

/* Songs: what is known about each, and finding them by name or producer */
export module songs;

import std;
import magic_enum;

export enum Singer : std::uint32_t {
    NO_VIRTUAL_SINGER = 0,
    Miku  = 1 << 1,
    Rin   = 1 << 2,
    Len   = 1 << 3,
    Luka  = 1 << 4,
    MEIKO = 1 << 5,
    KAITO = 1 << 6,
    Teto  = 1 << 7,
    Gumi  = 1 << 8,
};

template <>
struct magic_enum::customize::enum_range<Singer> {
  static constexpr bool is_flags = true;
};

export struct Song
{
    using sv = std::string_view;
    using osv = std::optional<std::string_view>;
    using oui = std::optional<std::uint64_t>;
    constexpr Song(osv jp_name, osv romanji_name, sv name, Singer singer, sv producer, oui db_id = std::nullopt, osv disam = std::nullopt, std::optional<Singer> minor_roles = std::nullopt, osv emoji_override = std::nullopt) noexcept :
        jp_name(jp_name),
        romanji_name(romanji_name),
        name(name),
        singer(singer),
        producer(producer),
        vocadb_id(db_id),
        disambiguation(disam),
        minor_roles(minor_roles),
        emoji_override(emoji_override)
    {
    }
    constexpr Song() noexcept = default; // Needed for tables::materialize
    std::optional<std::string_view> jp_name;
    std::optional<std::string_view> romanji_name;
    std::string_view name; // en
    Singer singer;
    std::string_view producer;
    std::optional<std::uint64_t> vocadb_id;
    std::optional<std::string_view> disambiguation;
    std::optional<Singer> minor_roles;
    std::optional<std::string_view> emoji_override; // keep last

    std::optional<std::string_view> cf_jp_name;
    std::optional<std::string_view> cf_romanji_name;
    std::string_view cf_name;
    std::string_view cf_producer;
};

export struct AltName
{
    constexpr AltName(std::string_view alt_name, std::string_view name) noexcept :
        alt_name(alt_name),
        name(name)
    { }
    constexpr AltName() noexcept = default; // Needed for tables::materialize
    std::string_view alt_name;
    std::string_view name;
    std::string_view cf_alt_name;
};

/* Sorted by casefolded name. The table itself is in songs-table.cppm. */
export extern const std::span<const Song> songs;
export extern const std::span<const AltName> alt_names;

/* By name, romanji, alternative or Japanese name. Nothing if several songs
 * match and the producer doesn't settle it. */
export [[nodiscard]]
std::optional<Song> lookup_song(std::string_view needle, std::optional<std::string_view> producer = std::nullopt);

/* By name only */
export [[nodiscard]]
std::optional<Song> lookup_song_strict(std::string_view needle, std::optional<std::string_view> producer = std::nullopt);

/* Substring searches. The indexed ones also give each song's index in songs. */
export [[nodiscard]]
std::vector<Song> match_songs(std::string_view needle);
export [[nodiscard]]
std::vector<std::tuple<std::int64_t, Song>> match_songs_indexed(std::string_view needle);
export [[nodiscard]]
std::vector<Song> match_producers(std::string_view needle);
export [[nodiscard]]
std::vector<std::tuple<std::int64_t, Song>> match_producers_indexed(std::string_view needle);

export [[nodiscard]]
std::string get_random_songname(std::default_random_engine& rng_engine);

export void song_singer_emoji(std::ostream& os, const Song& song);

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
