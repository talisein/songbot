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

/* Questions about the VocaDB data. Apart from vocadb so that a new one doesn't
 * recompile the data. */
export module vocadb.queries;

import std;
import vocadb;

export namespace vocadb
{
  /* The distinct producers whose name or aliases contain needle, whatever the
   * case, sorted by name. An empty needle matches all of them. */
  std::vector<artist_t> match_artists(std::string_view needle);
  std::optional<artist_t> find_artist(std::uint64_t id);

  /* Every song that credits the artist */
  std::vector<std::uint64_t> song_ids_for_artist(const artist_t& artist);
  /* Empty if the song or the credit doesn't exist */
  std::string_view artist_role_in_song(std::uint64_t vocadb_song_id, std::uint64_t artist_id);
}
