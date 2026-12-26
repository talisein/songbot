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

/* How often each song was played, overall and per series */
module concerts;

import std;
import :setlists;
import songs;
import tables;

namespace {
    constexpr bool always_true(const SetlistTrack&) { return true; }
    constexpr ConcertSeries tour_to_series(ConcertTour t) {
      auto c = std::ranges::find(concert_table, t, &Concert::short_name);
      return c->series;
    }
    constexpr bool is_miku_expo(const SetlistTrack& t) {
      return tour_to_series(t.concert_short_name) == MIKU_EXPO;
    }
    constexpr bool is_mirai(const SetlistTrack& t) {
      return tour_to_series(t.concert_short_name) == MAGICAL_MIRAI;
    }
    constexpr bool is_miku_with_you(const SetlistTrack& t) {
      return tour_to_series(t.concert_short_name) == MIKU_WITH_YOU;
    }
    constexpr bool is_mikupa(const SetlistTrack& t) {
      return tour_to_series(t.concert_short_name) == MIKUPA;
    }
    constexpr bool is_snow_miku(const SetlistTrack& t) {
      return tour_to_series(t.concert_short_name) == SNOW_MIKU;
    }

    template<auto Filter = always_true>
    consteval auto generate_song_frequency()
    {
        std::vector<song_frequency> freqs;
        auto tracks = std::views::filter(setlist_table, Filter) | std::ranges::to<std::vector>();
        std::ranges::stable_sort(tracks, [](const auto &l, const auto &r) {
          if (l.song == r.song) {
            return std::ranges::less{}(l.producer, r.producer);
          } else {
            return std::ranges::less{}(l.song, r.song);
          }
        });
        std::string_view prev_song;
        std::optional<std::string_view> prev_producer;
        std::size_t count = 0;
        auto out = std::back_inserter(freqs);
        for (auto track : tracks) {
            if (track.song == prev_song && track.producer == prev_producer) {
                ++count;
            } else { /* name != prev_name */
                if (count != 0) {
                    out = song_frequency{prev_song, prev_producer, count};
                    prev_song = track.song;
                    prev_producer = track.producer;
                    count = 1;
                } else {
                    prev_song = track.song;
                    prev_producer = track.producer;
                    count = 1;
                }
            }
        }
        out = song_frequency{prev_song, prev_producer, count};

        std::ranges::stable_sort(freqs, std::ranges::greater{}, &song_frequency::count);
        return freqs;
    }
}

constexpr std::array table_all = tables::materialize<generate_song_frequency<>>();
constexpr std::array table_expo = tables::materialize<generate_song_frequency<is_miku_expo>>();
constexpr std::array table_mirai = tables::materialize<generate_song_frequency<is_mirai>>();
constexpr std::array table_mwy = tables::materialize<generate_song_frequency<is_miku_with_you>>();
constexpr std::array table_mikupa = tables::materialize<generate_song_frequency<is_mikupa>>();
constexpr std::array table_snowmiku = tables::materialize<generate_song_frequency<is_snow_miku>>();

constinit const std::span<const song_frequency> song_frequencies {table_all};
constinit const std::span<const song_frequency> song_frequencies_expo {table_expo};
constinit const std::span<const song_frequency> song_frequencies_mirai {table_mirai};
constinit const std::span<const song_frequency> song_frequencies_mwy {table_mwy};
constinit const std::span<const song_frequency> song_frequencies_mikupa {table_mikupa};
constinit const std::span<const song_frequency> song_frequencies_snowmiku {table_snowmiku};

std::size_t get_song_frequency_rank(std::string_view song_name)
{
    auto rng = table_all | std::views::enumerate;
    auto it = std::ranges::find(rng, song_name,
                                [&](const auto& tuple) { return std::get<1>(tuple).song_name; });
    if (it == std::ranges::end(rng)) {
        return songs.size();
    } else {
        return std::get<0>(*it) + 1;
    }
}
