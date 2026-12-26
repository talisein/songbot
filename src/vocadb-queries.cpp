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

module vocadb.queries;

import std;
import text;
import vocadb;

namespace vocadb
{
  using namespace std::literals;

  std::vector<artist_t> match_artists(std::string_view needle)
  {
    auto cf_needle = text::to_nfkc_casefold(needle);
    std::map<std::uint64_t, artist_t> artist_map;

    for (const auto& vsong : songs) {
      for (const auto& sa : vsong.artists) {
        if (!sa.artist.has_value()) continue;
        if (!sa.categories.contains("Producer"sv)) continue;
        const auto& a = *sa.artist;
        if (artist_map.contains(a.id)) continue;

        bool matches = cf_needle.empty();
        if (!matches && a.name.has_value()) {
          auto cf = text::to_nfkc_casefold(*a.name);
          matches = std::ranges::contains_subrange(cf, cf_needle);
        }
        if (!matches && a.additional_names.has_value()) {
          auto cf = text::to_nfkc_casefold(*a.additional_names);
          matches = std::ranges::contains_subrange(cf, cf_needle);
        }

        if (matches) {
          artist_map.emplace(a.id, a);
        }
      }
    }

    auto result = artist_map | std::views::values | std::ranges::to<std::vector>();
    std::ranges::sort(result, {}, [](const artist_t& a) {
      return a.name.value_or(""sv);
    });
    return result;
  }

  std::vector<std::uint64_t> song_ids_for_artist(const artist_t& artist)
  {
    std::vector<std::uint64_t> ids;
    for (const auto& vsong : songs) {
      for (const auto& sa : vsong.artists) {
        if (sa.artist.has_value() && sa.artist->id == artist.id) {
          ids.push_back(vsong.id);
          break;
        }
      }
    }
    return ids;
  }

  std::string_view artist_role_in_song(std::uint64_t vocadb_song_id, std::uint64_t artist_id)
  {
    auto it = std::ranges::find(songs, vocadb_song_id, &song::id);
    if (it == std::ranges::end(songs)) return {};
    auto sa = std::ranges::find_if(it->artists, [artist_id](const song_artists& sa) {
      return sa.artist.has_value() && sa.artist->id == artist_id;
    });
    if (sa == std::ranges::end(it->artists)) return {};
    return sa->roles;
  }

  std::optional<artist_t> find_artist(std::uint64_t id)
  {
    for (const auto& vsong : songs) {
      for (const auto& sa : vsong.artists) {
        if (sa.artist.has_value() && sa.artist->id == id) {
          return sa.artist;
        }
      }
    }
    return std::nullopt;
  }
}
