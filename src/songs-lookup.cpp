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

/* The casefolded, sorted songs, the checks on them, and lookup by name */
module songs;

import std;
import songs.table;
import tables;
import text;

using namespace std::literals;

constexpr std::vector<Song> generate_songs_incomplete()
{
    return {std::from_range, song_table};
}

constexpr auto casefolded_song_names_tuple = [] {
  constexpr auto all_chars_data = tables::generate_casefolded_fields<generate_songs_incomplete, 2, 4,
                                                                     &Song::jp_name, &Song::romanji_name, &Song::name, &Song::producer>();

    constexpr auto total_chars = std::get<2>(all_chars_data);
    std::array<char, total_chars> result_chars;
    const auto& allchars = std::get<0>(all_chars_data);
    std::ranges::copy(allchars | std::views::take(total_chars), result_chars.begin());

    const auto& string_lengths = std::get<1>(all_chars_data);
    constexpr auto total_string_lengths = std::get<3>(all_chars_data);
    std::array<std::size_t, total_string_lengths> result_string_lengths;
    std::ranges::copy(string_lengths | std::views::take(total_string_lengths), result_string_lengths.begin());
    return std::tuple{result_chars, result_string_lengths};
}();

consteval std::vector<Song> generate_songs()
{
    auto res = tables::merge_casefolded_fields_from_tuple<Song, generate_songs_incomplete,
                                                        2, 4,
                                                        &Song::cf_jp_name,
                                                        &Song::cf_romanji_name,
                                                        &Song::cf_name,
                                                        &Song::cf_producer>(casefolded_song_names_tuple);
    std::ranges::stable_sort(res, {}, &Song::cf_name);
    return res;
}

constexpr std::array sorted_songs = tables::materialize<generate_songs>();
constinit const std::span<const Song> songs {sorted_songs};

/* There must not be any duplicate songnames in songs. Its sorted, so just check adjacency. */
constexpr auto songs_have_same_names = [](auto l, auto r) constexpr {
    return l.cf_name == r.cf_name && l.disambiguation == r.disambiguation;
};
static_assert(std::ranges::adjacent_find(sorted_songs, songs_have_same_names) == std::ranges::end(sorted_songs),
              std::ranges::adjacent_find(sorted_songs, songs_have_same_names)->cf_name);

/* Everything needs a date. Sometimes. */
//constexpr auto song_has_no_date = [](const auto& song) constexpr { return song.published == 0y/0/0;};
//static_assert(std::ranges::none_of(sorted_songs, song_has_no_date),
//              std::ranges::find_if(sorted_songs, song_has_no_date)->name);

/* jp_name shouldn't equal name */
constexpr auto song_has_same_jp_en_name = [](const auto& song) constexpr { return song.jp_name.transform([sn = song.name](auto &jp_name) constexpr -> bool { return jp_name == sn; }).value_or(false); };
static_assert(std::ranges::none_of(sorted_songs, song_has_same_jp_en_name),
              std::ranges::find_if(sorted_songs, song_has_same_jp_en_name)->name);

/* romanji shouldn't equal jp_name */
constexpr auto song_has_same_jp_romanji_name = [](const auto& song) constexpr {
    return song.romanji_name.transform([jp_sn = song.jp_name](auto &romanji_name) constexpr -> bool { return romanji_name == jp_sn; }).value_or(false);
};
static_assert(std::ranges::none_of(sorted_songs, song_has_same_jp_romanji_name),
              std::ranges::find_if(sorted_songs, song_has_same_jp_romanji_name)->name);

/* Songs should have a vocadb id unless they are NO_VIRTUAL_SINGER */
constexpr auto song_has_no_vocadb_id = [](const auto &song) constexpr {
    return !song.vocadb_id && (song.singer != NO_VIRTUAL_SINGER) && (song.producer != "Kodo"sv);
};
static_assert(std::ranges::none_of(sorted_songs, song_has_no_vocadb_id),
              std::ranges::find_if(sorted_songs, song_has_no_vocadb_id)->name);

constexpr std::vector<AltName> generate_altnames_incomplete()
{
    return {std::from_range, alt_name_table};
}

constexpr auto casefolded_altnames_tuple = [] {
    constexpr auto all_chars_data = tables::generate_casefolded_fields<generate_altnames_incomplete, 0, 1,
                                                                     &AltName::alt_name>();

    constexpr auto total_chars = std::get<2>(all_chars_data);
    std::array<char, total_chars> result_chars;
    const auto& allchars = std::get<0>(all_chars_data);
    std::ranges::copy(allchars | std::views::take(total_chars), result_chars.begin());

    const auto& string_lengths = std::get<1>(all_chars_data);
    constexpr auto total_string_lengths = std::get<3>(all_chars_data);
    std::array<std::size_t, total_string_lengths> result_string_lengths;
    std::ranges::copy(string_lengths | std::views::take(total_string_lengths), result_string_lengths.begin());
    return std::tuple{result_chars, result_string_lengths};
}();

consteval std::vector<AltName> generate_altnames()
{
    auto res = tables::merge_casefolded_fields_from_tuple<AltName, generate_altnames_incomplete,
                                                        0, 1,
                                                        &AltName::cf_alt_name>(casefolded_altnames_tuple);
    std::ranges::stable_sort(res, {}, &AltName::cf_alt_name);
    return res;
}

constexpr std::array sorted_alt_names = tables::materialize<generate_altnames>();
constinit const std::span<const AltName> alt_names {sorted_alt_names};

[[nodiscard]] constexpr
std::optional<Song>
lookup1(auto&& rng, std::optional<std::string_view> producer = std::nullopt)
{
    if (std::ranges::distance(rng) == 1)
        return *std::ranges::begin(rng);

    if (!producer) return std::nullopt;

    auto producer_rng = rng | tables::make_needle_filter<&Song::producer>(*producer);

    if (std::ranges::distance(producer_rng) == 1)
        return *std::ranges::begin(producer_rng);

    return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<Song> find_song(std::string_view needle, std::optional<std::string_view> producer = std::nullopt)
{
    const auto casefolded_needle = text::to_nfkc_casefold(needle);
    if (auto rng = std::ranges::equal_range(sorted_songs, casefolded_needle, std::ranges::less{}, &Song::cf_name);
        !std::ranges::empty(rng))
    {
        return lookup1(std::move(rng), producer);
    }

    /* Romanji */
    if (auto rng = sorted_songs | tables::make_needle_filter<&Song::cf_romanji_name>(casefolded_needle);
        !std::ranges::empty(rng))
    {
        return lookup1(std::move(rng), producer);
    }

    /* Alt name */
    if (auto alt_rng = sorted_alt_names | tables::make_needle_filter<&AltName::cf_alt_name>(casefolded_needle);
        !std::ranges::empty(alt_rng))
    {
        if (std::ranges::distance(alt_rng) != 1) return std::nullopt;

        auto rng = sorted_songs | tables::make_needle_filter<&Song::name>(std::ranges::begin(alt_rng)->name);
        return lookup1(std::move(rng), producer);
    }

    /* Try japanese */
    if (auto rng = sorted_songs | tables::make_needle_filter<&Song::cf_jp_name>(casefolded_needle);
        !std::ranges::empty(rng))
    {
        return lookup1(std::move(rng), producer);
    }

    return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<Song> find_song_strict(std::string_view needle, std::optional<std::string_view> producer = std::nullopt)
{
    const auto casefolded_needle = text::to_nfkc_casefold(needle);
    if (auto rng = std::ranges::equal_range(sorted_songs, casefolded_needle, std::ranges::less{}, &Song::cf_name);
        !std::ranges::empty(rng))
    {
        return lookup1(std::move(rng), producer);
    }

    return std::nullopt;
}

static_assert(std::ranges::all_of(sorted_alt_names, [](const AltName& a) { return find_song(a.name).has_value(); }),
              "AltName::name target not found in songs array");

std::optional<Song> lookup_song(std::string_view needle, std::optional<std::string_view> producer)
{
    return find_song(needle, producer);
}

std::optional<Song> lookup_song_strict(std::string_view needle, std::optional<std::string_view> producer)
{
    return find_song_strict(needle, producer);
}
