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
module songs;

import std;
import magic_enum;
import text;
import uni_algo;

namespace {
    using namespace std::literals;

    std::string singer_to_emoji(Singer s)
    {
        std::ostringstream ss;
        if (magic_enum::enum_flags_test(s, Miku)) {
            ss << "<:miku:235217471982927874>";
        }
        if (magic_enum::enum_flags_test(s, Rin)) {
            ss << "<:rin:235215581278633984>";
        }
        if (magic_enum::enum_flags_test(s, Len)) {
            ss << "<:len:235217877446295553>";
        }
        if (magic_enum::enum_flags_test(s, Luka)) {
            ss << "<:luka:235216119403773952>";
        }
        if (magic_enum::enum_flags_test(s, MEIKO)) {
            ss << "<:meikolove:314486872317493260>";
        }
        if (magic_enum::enum_flags_test(s, KAITO)) {
            ss << "<:kaito:254038928921722880>";
        }
        if (magic_enum::enum_flags_test(s, Teto)) {
            ss << "<:tetolove:519149276907962388>";
        }
        if (magic_enum::enum_flags_test(s, Gumi)) {
           ss << "<:gumiblush:602030455671488522>";
        }
        return ss.str();
    }

    /* Returns the longest prefix of s that is at most max_bytes bytes and ends on a grapheme cluster boundary. */
    std::string_view utf8_truncate(std::string_view s, std::size_t max_bytes)
    {
        if (s.size() <= max_bytes) return s;
        std::size_t safe_len = 0;
        for (auto cluster : una::ranges::grapheme::utf8_view{s}) {
            if (safe_len + cluster.size() > max_bytes) break;
            safe_len += cluster.size();
        }
        return s.substr(0, safe_len);
    }
}

void
song_singer_emoji(std::ostream& os, const Song& song)
{
    if (song.emoji_override) {
        os << *song.emoji_override;
    } else {
        os << singer_to_emoji(song.singer);
    }
    if (song.minor_roles) {
        os << " with " << singer_to_emoji(*song.minor_roles);
    }
}

std::format_context::iterator
std::formatter<Song>::format(const Song& song, std::format_context& ctx) const
{
    std::ostringstream out;
    const bool is_linktext = song.vocadb_id.has_value();
    if (is_linktext) {
        out << '[';
    }
    if (song.jp_name) {
        out << text::escape_markdown(una::norm::to_nfc_utf8(*song.jp_name), is_linktext) << ' ';
        if (song.romanji_name && *song.cf_romanji_name != song.cf_name) {
            out << "(" << text::escape_markdown(una::norm::to_nfc_utf8(*song.romanji_name), is_linktext) << ") ";
        }
        out << "/ ";
    } else {
        // romanji but no jp could be other languages (Venus at the fingertips)
        if (song.romanji_name) {
            out << text::escape_markdown(una::norm::to_nfc_utf8(*song.romanji_name), is_linktext) << " / ";
        }

    }
    out << text::escape_markdown(song.name, is_linktext);
    if (is_linktext) {
        /* to_string avoids locale-dependent digit grouping in URLs */
        out << "](https://vocadb.net/S/" << std::to_string(*song.vocadb_id) << ')';
    }
    if (song.singer != NO_VIRTUAL_SINGER) {
        out << " feat. ";
        if (!no_emoji) {
            song_singer_emoji(out, song);
        } else {
            out << magic_enum::enum_flags_name(song.singer);
            /* magic_enum >= 0.10 names a flags enum's zero, so guard it */
            if (song.minor_roles && *song.minor_roles != NO_VIRTUAL_SINGER) {
                out << " with " << magic_enum::enum_flags_name(*song.minor_roles);
            }
        }
    }
    out << " by " << text::escape_markdown(song.producer);
    if (song.singer == NO_VIRTUAL_SINGER
        && (song.minor_roles || song.emoji_override))
    {
        auto emoji = song.emoji_override.transform([](auto sv) { return std::string(sv); })
            .or_else([&song] { return song.minor_roles.transform(&singer_to_emoji); });
        if (emoji) {
            out << " with " << *emoji;
        }
    }
    return std::ranges::copy(std::move(out).str(), ctx.out()).out;
}

std::string
get_autocomplete_text_for_song(const Song& song)
{
    constexpr std::size_t BY_SEP_LEN = 4; /* " by " */
    constexpr std::size_t MAX_PRODUCER = 40;
    constexpr std::size_t ELLIPSIS_LEN = 3;

    auto prod = song.producer.size() > MAX_PRODUCER
        ? std::string(utf8_truncate(song.producer, MAX_PRODUCER - ELLIPSIS_LEN)) + "..."
        : std::string(song.producer);
    const auto name_budget = AUTOCOMPLETE_CHOICE_NAME_MAX_LENGTH - BY_SEP_LEN - prod.size();
    auto name = song.name.size() > name_budget
        ? std::string(utf8_truncate(song.name, name_budget - ELLIPSIS_LEN)) + "..."
        : std::string(song.name);
    return una::norm::to_nfc_utf8(std::format("{} by {}", name, prod));
}
