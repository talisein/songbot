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

/* Checks on the concert data, and lookups in it */
module concerts;

import std;
import :setlists;
import songs;
import songbot.errors;
import magic_enum;
import tables;
import text;

constinit const std::span<const Concert> concerts {concert_table};
constinit const std::span<const SetlistTrack> setlists {setlist_table};

std::string_view
tour_to_string(ConcertTour tour)
{
//    return magic_enum::enum_name(tour);
    using namespace std::literals;
    return magic_enum::enum_switch([] (auto val) -> std::string_view{
        constexpr ConcertTour tour = val;
        switch (tour) {
            case MIKUFES09:     return "MikuFES09"sv;
            case MIKUFES24:     return "MikuFES24"sv;
            case SANKYUGD:      return "39GD"sv;
            case SANKYUGDF:     return "F39GD"sv;
/*          case MP2011Tokyo:   return "MikuPa 2011 Tokyo"sv;
            case MP2011Sapporo: return "MikuPa 2011 Sapporo"sv;
            case MP2011SG:      return "MikuPa 2011 Singapore"sv;
            case MP2012Tokyo:   return "MikuPa 2012 Tokyo"sv;
            case MP2012HKTW:    return "MikuPa 2012 HKTW"sv;
            case MP2013Sapporo: return "MikuPa 2013 Sapporo"sv;
            case MP2013Kansai:  return "MikuPa 2013 Kansai"sv;*/
            case MM2022:        return "MM10th"sv;
            case MM10Sapporo:   return "MM10th Sapporo"sv;
            case KAGA14:        return "Kagamine 14th"sv;
            case ZERO:          return "Untitled 0"sv;
            case GALAXY2020:    return "Galaxy 2020"sv;
            case GALAXY2021:    return "Galaxy 2021"sv;
            case MEREWIND:      return "MERewind"sv;
            case MEREWINDPLUS:  return "MERewind+"sv;
            default:
                return magic_enum::enum_name(tour);
        }
        }, tour, std::string_view());
}

std::optional<ConcertTour>
tour_from_string(std::string_view tour)
{
    auto needle = text::to_nfkc_casefold(tour);
    constexpr auto tours = magic_enum::enum_values<ConcertTour>();
    auto it = std::ranges::find(tours,
                                needle,
                                [](ConcertTour tour) constexpr { return text::to_nfkc_casefold(tour_to_string(tour)); });
    if (it != std::ranges::end(tours))
        return *it;
    return std::nullopt;
}

static_assert(std::ranges::is_sorted(concert_table, {}, &Concert::date),
              magic_enum::enum_name(std::ranges::is_sorted_until(concert_table, {}, &Concert::date)->short_name));

std::optional<Concert> lookup_concert(ConcertTour tour)
{
    auto it = std::ranges::find(concert_table, tour, &Concert::short_name);
    if (it == std::ranges::end(concert_table)) return std::nullopt;
    return *it;
}

std::optional<Concert> lookup_concert(std::string_view tour)
{
    auto t = tour_from_string(tour);
    if (!t) return std::nullopt;
    return lookup_concert(*t);
}

std::vector<Concert> match_concerts(std::string_view needle)
{
    const auto name_matches_needle = [needle = text::to_nfkc_casefold(needle)]
        (const Concert& concert) constexpr {
        return std::ranges::contains_subrange(text::to_nfkc_casefold(tour_to_string(concert.short_name)), needle) ||
               std::ranges::contains_subrange(text::to_nfkc_casefold(concert.name), needle);
    };
    return concert_table | std::views::filter(name_matches_needle) | std::ranges::to<std::vector>();
}

constexpr bool song_matches_track(const Song& s, const SetlistTrack& track)
{
    return s.name == track.song &&
           track.producer.transform([&](const auto& p) { return s.producer == p; }).value_or(true);
}

std::expected<Song, std::error_code>
find_song_for_track(const SetlistTrack& track)
{
    auto matches = songs | std::views::filter([&](const Song& s) { return song_matches_track(s, track); });

    auto it = std::ranges::begin(matches);
    if (it == std::ranges::end(matches))
        return std::unexpected(make_error_code(songbot_error::no_match));
    Song first = *it;
    ++it;
    if (!track.producer && it != std::ranges::end(matches))
        return std::unexpected(make_error_code(songbot_error::multiple_matches));
    return first;
}

constexpr auto setlists_by_song = tables::materialize<[]() {
    auto copy = setlist_table;
    std::ranges::sort(copy, {}, &SetlistTrack::song);
    return copy;
}>();

bool song_is_concert_track(const Song& song)
{
    auto [first, last] = std::ranges::equal_range(setlists_by_song, song.name, {}, &SetlistTrack::song);
    return std::ranges::any_of(first, last, [&](const SetlistTrack& t) { return song_matches_track(song, t); });
}

/* Check that all concerts are ordered chronologically */
constexpr auto get_track_date = [](const auto& track) constexpr {
    return std::ranges::find_if(concert_table, [&track](const auto &concert) constexpr {
        return concert.short_name == track.concert_short_name;
    })->date;
};
static_assert(std::ranges::is_sorted(setlist_table, {}, get_track_date),
              magic_enum::enum_name(std::ranges::is_sorted_until(setlist_table, {}, get_track_date)->concert_short_name));

/* Check that every concert has a setlist defined */
constexpr auto concert_has_setlist = [](const auto &concert) constexpr {
    return std::ranges::contains(setlist_table, concert.short_name, &SetlistTrack::concert_short_name) || concert.date >= get_build_date();
};

static_assert(std::ranges::all_of(concert_table, concert_has_setlist),
              magic_enum::enum_name(std::ranges::find_if_not(concert_table, concert_has_setlist)->short_name));

std::vector<SetlistTrack> get_setlist(ConcertTour tour)
{
    return setlist_table
           | std::views::filter([&](const auto &track) { return track.concert_short_name == tour; })
           | std::ranges::to<std::vector<SetlistTrack>>();
}

std::vector<SetlistTrack> get_setlist(std::string_view tour)
{
    auto concert = lookup_concert(tour);
    if (!concert) return {};
    return get_setlist(concert->short_name);
}

std::span<const SetlistTrack> get_setlists() { return setlists; }
std::span<const Concert> get_concerts() { return concerts; }

void
track_singer_emoji(std::ostream& os, const SetlistTrack& track, const Song& song)
{
  if (track.emoji_override) {
    os << *track.emoji_override;
  } else {
    song_singer_emoji(os, song);
  }
}
