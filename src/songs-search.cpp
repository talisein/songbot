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

module songs;

import std;
import text;

std::vector<Song> match_songs(std::string_view needle)
{
    auto cf_needle = text::to_nfkc_casefold(needle);
    const auto name_matches_needle = [needle = cf_needle]
        (const Song& song) constexpr {
        return std::ranges::contains_subrange(song.cf_name, needle);
    };
    auto comparitor = [](const Song& a, const Song& b) constexpr { return a.name < b.name; };
    auto res = songs | std::views::filter(name_matches_needle) | std::ranges::to<std::set>(comparitor);
    constexpr auto MAX_AUTOCOMPLETE_CHOICES = 25Z;

    if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
        return std::views::common(res) | std::ranges::to<std::vector>();
    }

    const auto has_romanji = [](const auto &song) constexpr {
        return song.cf_romanji_name.has_value(); };
    const auto romanji_matches_needle = [needle = cf_needle]
        (const Song& song) {
        return std::ranges::contains_subrange(*song.cf_romanji_name, needle);
    };
    std::ranges::copy_if(std::views::filter(songs, has_romanji),
                         std::inserter(res, std::ranges::begin(res)),
                         romanji_matches_needle);

    if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
        return std::views::common(res) | std::ranges::to<std::vector>();
    }

    const auto has_jp = [](const auto &song) constexpr {
        return song.cf_jp_name.has_value(); };
    const auto jp_matches_needle = [needle = cf_needle]
        (const Song& song) {
        return std::ranges::contains_subrange(*song.cf_jp_name, needle);
    };

    std::ranges::copy_if(std::views::filter(songs, has_jp),
                         std::inserter(res, std::ranges::begin(res)),
                         jp_matches_needle);

    if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
        return std::views::common(res) | std::ranges::to<std::vector>();
    }


    const auto altname_matches_needle = [needle = cf_needle]
        (const AltName& altname) {
        return std::ranges::contains_subrange(altname.cf_alt_name, needle);
    };

    std::ranges::copy(
        std::views::filter(alt_names, altname_matches_needle)
        | std::views::transform([](const AltName& altname) { return lookup_song(altname.name); })
        | std::views::filter([](const auto& s) { return s.has_value(); })
        | std::views::transform([](const auto& s) { return *s; }),
        std::inserter(res, std::ranges::begin(res)));

    return res | std::ranges::to<std::vector>();
}

std::vector<std::tuple<std::int64_t, Song>> match_songs_indexed(std::string_view needle)
{
  auto indexed_songs = std::views::enumerate(songs);
  auto cf_needle = text::to_nfkc_casefold(needle);

  const auto name_matches_needle = [needle = cf_needle]
    (const auto& pair) constexpr {
    return std::ranges::contains_subrange(std::get<1>(pair).cf_name, needle);
  };
  auto comparitor = [](const auto& a, const auto& b) constexpr { return std::get<0>(a) < std::get<0>(b); };
  auto res = indexed_songs | std::views::filter(name_matches_needle) | std::ranges::to<std::set>(comparitor);

  constexpr auto MAX_AUTOCOMPLETE_CHOICES = 25Z;

  if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
    return std::views::common(res) | std::ranges::to<std::vector>();
  }

  const auto has_romanji = [](const auto &pair) constexpr {
    return std::get<1>(pair).cf_romanji_name.has_value(); };
  const auto romanji_matches_needle = [needle = cf_needle]
    (const auto& pair) {
    return std::ranges::contains_subrange(*std::get<1>(pair).cf_romanji_name, needle);
  };
  std::ranges::copy_if(std::views::filter(indexed_songs, has_romanji),
                       std::inserter(res, std::ranges::begin(res)),
                       romanji_matches_needle);

  if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
    return std::views::common(res) | std::ranges::to<std::vector>();
  }


  const auto has_jp = [](const auto &pair) constexpr {
    return std::get<1>(pair).cf_jp_name.has_value(); };
  const auto jp_matches_needle = [needle = cf_needle]
    (const auto& pair) {
    return std::ranges::contains_subrange(*std::get<1>(pair).cf_jp_name, needle);
  };

  std::ranges::copy_if(std::views::filter(indexed_songs, has_jp),
                       std::inserter(res, std::ranges::begin(res)),
                       jp_matches_needle);

  if (res.size() >= MAX_AUTOCOMPLETE_CHOICES) {
    return std::views::common(res) | std::ranges::to<std::vector>();
  }


  const auto altname_matches_needle = [needle = cf_needle]
    (const AltName& altname) {
    return std::ranges::contains_subrange(altname.cf_alt_name, needle);
  };

  std::ranges::copy(
      std::views::filter(alt_names, altname_matches_needle)
      | std::views::transform([&indexed_songs](const AltName& altname) -> std::optional<std::tuple<std::int64_t, Song>> {
          auto it = std::ranges::find(indexed_songs, altname.name, [](const auto& p) { return std::get<1>(p).name; });
          if (it == std::ranges::end(indexed_songs)) return std::nullopt;
          return *it;
      })
      | std::views::filter([](const auto& s) { return s.has_value(); })
      | std::views::transform([](const auto& s) { return *s; }),
      std::inserter(res, std::ranges::begin(res)));
  return res | std::ranges::to<std::vector>();

}

std::vector<Song> match_producers(std::string_view needle)
{
  auto cf_needle = text::to_nfkc_casefold(needle);
  const auto producer_matches_needle = [needle = cf_needle]
    (const Song& song) constexpr {
    return std::ranges::contains_subrange(song.cf_producer, needle);
  };
  auto comparitor = [](const Song& a, const Song& b) constexpr { return a.name < b.name; };
  auto res = songs | std::views::filter(producer_matches_needle) | std::ranges::to<std::set>(comparitor);
  return std::views::common(res) | std::ranges::to<std::vector>();
}

std::vector<std::tuple<std::int64_t, Song>> match_producers_indexed(std::string_view needle)
{
  auto indexed_songs = std::views::enumerate(songs);
  auto cf_needle = text::to_nfkc_casefold(needle);

  const auto producer_matches_needle = [needle = cf_needle]
    (const auto& pair) constexpr {
    return std::ranges::contains_subrange(std::get<1>(pair).cf_producer, needle);
  };
  auto comparitor = [](const auto& a, const auto& b) constexpr { return std::get<0>(a) < std::get<0>(b); };
  auto res = indexed_songs | std::views::filter(producer_matches_needle) | std::ranges::to<std::set>(comparitor);

  return std::views::common(res) | std::ranges::to<std::vector>();
}


std::string
get_random_songname(std::default_random_engine& rng_engine)
{
    std::uniform_int_distribution<std::size_t> dist(0, songs.size() - 1);
    const auto& song = songs[dist(rng_engine)];

    return std::format("{} by {}", song.name, song.producer);
}
