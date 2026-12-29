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
/* How a setlist reads and what it is sent as */
module commands:setlist_message;

import std;
import dpp;
import concerts;
import songs;

std::vector<std::string> get_header_lines(const Concert& concert);

/* What a song's line says after its position */
using song_text = std::string (*)(const Concert& concert, const SetlistTrack& track, const Song& song);

/* The name with a link, the singers and the producer */
std::string credited_song(const Concert& concert, const SetlistTrack& track, const Song& song);
/* The name, and each singer with what they wore. Those where we don't know are last. */
std::string song_with_modules(const Concert& concert, const SetlistTrack& track, const Song& song);

std::vector<std::string> get_setlist_lines(const Concert& concert, song_text text = credited_song);

/* Builder for a setlist Discord reply. Inherits dpp::component (the body
 * cot_container) and tracks character count so build_messages() can split
 * across multiple follow-up messages when needed. */
class setlist_message : public dpp::component {
public:
    explicit setlist_message(const Concert& concert, bool suppress_spoiler = false);
    void set_header(const std::vector<std::string>& header_lines, const Concert& concert);
    void set_body(std::string_view body_text);
    std::size_t char_count() const { return header_char_count + body_char_count; }
    /* While the concert is a spoiler, the second button offers to post it the
     * other way: without the cover if this has one, or with it */
    [[nodiscard]] dpp::message to_message(bool use_ephemeral,
                                          std::optional<std::string> reveal_button_id,
                                          std::optional<std::string> other_cover_button_id = std::nullopt) const;
    /* With max_messages, a longer setlist ends with a link to the rest */
    [[nodiscard]] static std::vector<dpp::message> build_messages(
        const Concert& concert,
        const std::vector<std::string>& header_lines,
        const std::vector<std::string>& body_lines,
        bool use_ephemeral,
        std::optional<std::string> reveal_button_id,
        std::optional<std::string> other_cover_button_id = std::nullopt,
        bool suppress_spoiler = false,
        std::optional<std::size_t> max_messages = std::nullopt);

private:
    std::size_t header_char_count = 0;
    std::size_t body_char_count = 0;
    bool in_spoiler_window;
    bool is_spoiler; // and so covered
    std::optional<dpp::component> header_section;

    struct Thumbnail {
        std::string filename;
        std::string_view raw_data;
        std::string mime;
    };
    std::optional<Thumbnail> thumbnail;
};
