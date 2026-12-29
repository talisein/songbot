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
module commands;

import std;
import :setlist_message;
import :song_card;
import dpp;
import concerts;
import costumes;
import vocadb;
import markup;
import uni_algo;
import songs;
import text;
import bot;
import magic_enum;

namespace {
    constexpr std::size_t DISCORD_REPLY_LIMIT = 4000UZ;
}

std::vector<std::string>
get_header_lines(const Concert& concert)
{
    std::vector<std::string> headers;
    headers.push_back(std::format("## {}", concert.name));
    if (concert.last_date) {
        if (concert.date.year() != concert.last_date->year()) {
            headers.push_back(std::format("{:%A, %e %B %Y} – {:%A, %e %B %Y}", concert.date, *concert.last_date));
        } else if (concert.date.month() != concert.last_date->month()) {
            headers.push_back(std::format("{:%A, %b %e} – {:%A, %b %e %Y}", concert.date, *concert.last_date));
        } else {
            headers.push_back(std::format("{:%B %e (%a)}–{:%e (%a) %Y}", concert.date, *concert.last_date));
        }
    } else {
        headers.push_back(std::format("{:%A, %e %B %Y}", concert.date));
    }
    if (auto it = std::ranges::find(vocadb::events, concert.vocadb_event_id, &decltype(vocadb::events)::value_type::id);
        it != std::ranges::end(vocadb::events))
    {
        using namespace std::literals;
        std::vector<std::string> links;
        const auto is_official_weblink = [](const auto &link) static -> bool {
            return link.description.has_value() && link.url.has_value() && (
                0 == una::caseless::compare_utf8("Website (EN)"sv, *link.description) ||
                0 == una::caseless::compare_utf8("Website"sv, *link.description) ||
                0 == una::caseless::compare_utf8("Official website"sv, *link.description) ||
                0 == una::caseless::compare_utf8("mikuexpo.com"sv, *link.description) ||
                0 == una::caseless::compare_utf8("Official Page"sv, *link.description) ||
                0 == una::caseless::compare_utf8("Official Webpage"sv, *link.description));
        };
        for (const auto &link : std::views::filter(it->web_links, is_official_weblink) | std::views::take(1))
        {
            links.push_back(std::format("[Offical Website]({})", *link.url));
        }
        links.push_back(std::format("[VocaDB](https://vocadb.net/E/{}/{})", it->id, it->url_slug));
        const auto is_vocawiki_weblink = [](const auto &link) static -> bool {
            return link.url.has_value() && (
                una::caseless::find_utf8(*link.url, "vocaloid.wikia.com"sv) ||
                una::caseless::find_utf8(*link.url, "vocaloid.fandom.com"sv));
        };
        for (const auto &link : std::views::filter(it->web_links, is_vocawiki_weblink) | std::views::take(1))
        {
            links.push_back(std::format("[VocaWiki]({})", *link.url));
        }
        headers.push_back(std::format("-# {}", std::views::join_with(links, " — "sv) | std::ranges::to<std::string>()));
    }
    return headers;
}

namespace {
    bool
    is_concert_spoiler(const Concert& concert)
    {
        using namespace std::literals;
        return (std::chrono::system_clock::now() -
                static_cast<std::chrono::sys_days>(concert.last_date.value_or(concert.date))) < 36h;
    }

    void
    track_singer_emoji(std::ostream& os, const SetlistTrack& track, const Song& song)
    {
      if (track.emoji_override) {
        os << *track.emoji_override;
      } else {
        song_singer_emoji(os, song);
      }
    }
}

std::string
credited_song(const Concert&, const SetlistTrack& track, const Song& song)
{
    std::ostringstream ss;
    if (song.vocadb_id || track.remix_id) {
        auto id = track.remix_id.or_else([&] { return song.vocadb_id; });
        ss << '[' << text::escape_markdown(song.name, true);
        if (track.remix) {
            ss << ' ' << text::escape_markdown(*track.remix, true);
        }
        ss << "](https://vocadb.net/S/" << *id << ')';
    } else {
        ss << text::escape_markdown(song.name);
        if (track.remix) {
            ss << ' ' << text::escape_markdown(*track.remix);
        }
    }

    if (song.singer != NO_VIRTUAL_SINGER) {
        ss << " ";
        track_singer_emoji(ss, track, song);
    }
    ss << " by " << text::escape_markdown(song.producer);
    return ss.str();
}

std::string
song_with_modules(const Concert&, const SetlistTrack& track, const Song& song)
{
    std::ostringstream ss;
    ss << text::escape_markdown(song.name);
    if (track.remix) {
        ss << ' ' << text::escape_markdown(*track.remix);
    }
    if (track.costumes.empty()) {
        if (song.singer != NO_VIRTUAL_SINGER) {
            ss << ' ';
            track_singer_emoji(ss, track, song);
        }
        return ss.str();
    }

    std::vector<Singer> dressed;
    for (const auto costume : track.costumes) {
        const auto singer = costume_info(costume).singer;
        if (std::ranges::contains(dressed, singer)) {
            continue;
        }
        dressed.push_back(singer);
        ss << ' ' << singer_to_emoji(singer);
        std::string_view separator = " ";
        for (const auto& info : track.costumes | std::views::transform(costume_info)) {
            if (info.singer == singer) {
                ss << separator << link_to_costume(info);
                separator = ", ";
            }
        }
    }
    /* A module before their emoji would look like theirs, but none comes after */
    for (const auto singer : {Miku, Rin, Len, Luka, MEIKO, KAITO, Teto, Gumi}) {
        const bool sings = (song.singer & singer) || (song.minor_roles && (*song.minor_roles & singer));
        if (sings && !std::ranges::contains(dressed, singer)) {
            ss << ' ' << singer_to_emoji(singer);
        }
    }
    return ss.str();
}

std::vector<std::string>
get_setlist_lines(const Concert& concert, song_text text)
{
    std::vector<std::string> lines;
    auto setlist = get_setlist(concert.short_name);

    if (std::ranges::distance(setlist) == 0 && concert.date > get_build_date()) {
        lines.push_back(std::format("{} will first play on {}. I won't know the setlist until after that.",
                                       concert.name, concert.date));
        return lines;
    }

    for (auto &track : setlist) {
        auto song = lookup_song(track.song, track.producer);
        if (!song) {
            lines.push_back(std::format("{}. 🫠 '{}' I guess? This is a bug...\n", track.pos, track.song));
            continue;
        }

        std::ostringstream ss;

        using namespace std::literals;
        ss << std::format("- {}. {}",
                          track.pos,
                          track.variant.transform([](const auto& v) { return std::format("`{}` ", v); }).value_or(""s));
        ss << text(concert, track, *song);
        ss << "\n";
        lines.push_back(ss.str());
    }

    return lines;
}

setlist_message::setlist_message(const Concert& concert, bool suppress_spoiler)
{
    in_spoiler_window = is_concert_spoiler(concert);
    is_spoiler = !suppress_spoiler && in_spoiler_window;
    this->set_type(dpp::cot_container);
    this->set_accent(dpp::utility::rgb(134, 206, 203));
    if (is_spoiler) {
        this->set_spoiler(true);
    }
}

void
setlist_message::set_header(const std::vector<std::string>& header_lines, const Concert& concert)
{
    auto section = dpp::component().set_type(dpp::cot_section);
    for (const auto& line : header_lines) {
        section.add_component_v2(dpp::component().set_type(dpp::cot_text_display).set_content(line));
        header_char_count += line.size();
    }

    if (concert.vocadb_event_id) {
        auto it = std::ranges::find_if(vocadb::events, [id = concert.vocadb_event_id](const auto& event) {
            return event.id == id;
        });
        if (it != std::ranges::end(vocadb::events) &&
            it->main_picture.original &&
            it->main_picture.original->size() > 0)
        {
            using namespace std::literals;
            Thumbnail thumb;
            thumb.raw_data = std::string_view{
                reinterpret_cast<const char*>(it->main_picture.original->data()),
                it->main_picture.original->size_bytes()};
            thumb.filename = std::format("{}.{}", it->id,
                it->main_picture.original_file_ext.size() > 0
                    ? it->main_picture.original_file_ext : "jpg"sv);
            thumb.mime = it->main_picture.original_mime_type;
            if (thumb.mime.size() == 0 && it->main_picture.mime) {
                thumb.mime = it->main_picture.mime.value();
            }
            section.set_accessory(
                dpp::component().set_type(dpp::cot_thumbnail)
                    .set_thumbnail(std::format("attachment://{}", thumb.filename)));
            thumbnail = std::move(thumb);
        }
    }

    header_section = std::move(section);
}

void
setlist_message::set_body(std::string_view body_text)
{
    this->add_component_v2(
        dpp::component().set_type(dpp::cot_text_display).set_content(std::string(body_text)));
    body_char_count += body_text.size();
}

dpp::message
setlist_message::to_message(bool use_ephemeral, std::optional<std::string> reveal_button_id,
                             std::optional<std::string> other_cover_button_id) const
{
    const auto flags = dpp::message_flags::m_using_components_v2 |
                       (use_ephemeral ? dpp::message_flags::m_ephemeral : 0);
    auto real_msg = dpp::message().set_flags(flags);

    if (thumbnail) {
        real_msg.add_file(thumbnail->filename, thumbnail->raw_data, thumbnail->mime);
    }

    if (reveal_button_id.has_value()) {
        auto action_row = dpp::component().set_type(dpp::cot_action_row);
        action_row.add_component_v2(
            dpp::component().set_type(dpp::cot_button)
                .set_style(dpp::cos_primary)
                .set_label("Post Publicly")
                .set_id(reveal_button_id.value()));
        if (in_spoiler_window && other_cover_button_id.has_value()) {
            action_row.add_component_v2(
                dpp::component().set_type(dpp::cot_button)
                    .set_style(is_spoiler ? dpp::cos_danger : dpp::cos_secondary)
                    .set_label(is_spoiler ? "Post Publicly Without Spoiler Cover" : "Post Publicly With Spoiler Cover")
                    .set_id(other_cover_button_id.value()));
        }
        real_msg.add_component_v2(action_row);
    }

    if (header_section) {
        real_msg.add_component_v2(*header_section);
    }

    if (is_spoiler) {
        real_msg.add_component_v2(
            dpp::component().set_type(dpp::cot_text_display).set_content("Setlist Spoilers Below:"));
    }

    real_msg.add_component_v2(*this);
    return real_msg;
}

std::vector<dpp::message>
setlist_message::build_messages(
    const Concert& concert,
    const std::vector<std::string>& header_lines,
    const std::vector<std::string>& body_lines,
    bool use_ephemeral,
    std::optional<std::string> reveal_button_id,
    std::optional<std::string> other_cover_button_id,
    bool suppress_spoiler,
    std::optional<std::size_t> max_messages)
{
    const std::size_t header_size = std::ranges::fold_left(
        std::views::transform(header_lines, &std::string::size),
        0UZ, std::plus<std::size_t>());

    std::vector<std::string> chunks;
    std::ostringstream current;
    std::size_t current_header_size = header_size;

    for (const auto& line : body_lines) {
        if ((current.view().size() + line.size() + current_header_size) >= DISCORD_REPLY_LIMIT) {
            if (!current.view().empty()) {
                chunks.emplace_back(current.view());
                current.str({});
            }
            current_header_size = 0;
        }
        current << line;
    }
    if (!current.view().empty()) {
        chunks.emplace_back(current.view());
    }

    if (max_messages && *max_messages > 0 && chunks.size() > *max_messages) {
        chunks.resize(*max_messages);
        /* The site has them by the name of the enumerator, not tour_to_string() */
        const auto note = std::format("-# There is more: [the full setlist](https://mikutime.link/setlists/#{})\n",
                                      magic_enum::enum_name(concert.short_name));
        chunks.back() = shorten(chunks.back(), note,
                                DISCORD_REPLY_LIMIT - (chunks.size() == 1 ? header_size : 0UZ));
    }

    std::vector<dpp::message> result;
    result.reserve(chunks.size());
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        setlist_message msg(concert, suppress_spoiler);
        if (i == 0) {
            msg.set_header(header_lines, concert);
        }
        msg.set_body(chunks[i]);
        result.push_back(msg.to_message(use_ephemeral,
            i == 0 ? reveal_button_id : std::nullopt,
            i == 0 ? other_cover_button_id : std::nullopt));
    }
    return result;
}
