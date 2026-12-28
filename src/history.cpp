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
import :history;
import bot;
import dpp;
import prometheus;
import settings;
import songs;
import markup;
import concerts;
import games;

namespace
{
    std::string
    counted(std::size_t n, std::string_view noun)
    {
        return std::format("{} {}{}", n, noun, n == 1 ? "" : "s");
    }

    std::size_t
    count_tours(std::span<const live_event> shows)
    {
        return (shows | std::views::transform(&live_event::tour) | std::ranges::to<std::set>()).size();
    }

    /* "20 shows in 8 tours total. @username saw 12 across 5 tours." */
    std::string
    describe_counts(std::span<const live_event> played, std::span<const live_event> seen,
                    const std::optional<attendance>& attended)
    {
        const auto tours = count_tours(played);
        auto text = std::format("{} in {} total.", counted(played.size(), "show"), counted(tours, "tour"));
        if (attended && !seen.empty()) {
            text += std::format(" {} saw {}", attended->mention, seen.size());
            if (tours > 1) {
                text += std::format(" across {}", counted(count_tours(seen), "tour"));
            }
            text += '.';
        }
        return text;
    }
}

dpp::task<std::optional<attendance>>
co_attendance(const dpp::interaction_create_t& event, context* ctx)
{
    if (!ctx->has_settings()) {
        co_return std::nullopt;
    }
    const auto& user = event.command.usr;
    const auto stored = co_await ctx->store->co_attended(user.id);
    if (!stored) {
        /* Not whose: the privacy policy says that no user IDs are logged */
        ctx->log_error("Couldn't read the shows that a user attended: {}", stored.error().message());
        co_return std::nullopt;
    }
    if (stored->empty()) {
        co_return std::nullopt;
    }
    co_return attendance{user.get_mention(), merge_airings(*stored)};
}

dpp::task<std::expected<std::optional<std::set<std::string>>, std::error_code>>
co_attended_or_reply(const dpp::slashcommand_t& event, context* ctx, std::string_view command,
                     prometheus::Counter* success_counter, prometheus::Counter* failure_counter)
{
    const auto refusal = [](std::string text) {
        return dpp::message(std::move(text)).set_flags(dpp::message_flags::m_ephemeral);
    };
    if (!ctx->has_settings()) {
        const auto msg = refusal("I'm sorry, I can't look up what you attended right now.");
        const auto sent = co_await handle_reply(event.co_reply(msg), ctx, nullptr, nullptr);
        failure_counter->Increment();
        if (!sent) {
            co_return std::unexpected(sent.error());
        }
        co_return std::nullopt;
    }
    const auto stored = co_await ctx->store->co_attended(event.command.usr.id);
    if (!stored) {
        const auto msg = refusal("I'm sorry, I couldn't read your list of shows.");
        co_await handle_reply(event.co_reply(msg), ctx, nullptr, nullptr);
        failure_counter->Increment();
        co_return std::unexpected(stored.error());
    }
    if (stored->empty()) {
        const auto msg = refusal(std::format("I don't know of any shows you attended. Record some with `/attended`, "
                                             "then try `/{}` again.", command));
        if (const auto sent = co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter); !sent) {
            co_return std::unexpected(sent.error());
        }
        co_return std::nullopt;
    }
    co_return merge_airings(*stored);
}

concert_history
build_concert_history(const Song& song, bool include_spoilers, const std::optional<attendance>& attended)
{
    concert_history result;

    /* The latest first */
    const auto tracks = setlists | std::views::reverse
        | std::views::filter([&song](const SetlistTrack& track) { return exact_song_track_match(song, track); })
        | std::views::filter([include_spoilers](const SetlistTrack& track) {
              return include_spoilers || is_past_spoiler_window(track);
          })
        | std::ranges::to<std::vector>();

    if (tracks.empty()) {
        if (song_is_game_track(song)) {
            result.main_text = std::format("{} hasn't been performed at a concert yet, but it is in the Project DIVA games.", song);
        } else {
            result.main_text = std::format("{} isn't in a concert or game I know about yet — I just think it's neat!", song);
        }
        return result;
    }

    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto played = get_shows_played(tracks, now);
    std::vector<live_event> seen;
    if (attended) {
        std::ranges::copy_if(played, std::back_inserter(seen),
                             [&](const auto& show) { return attended->shows.contains(show_key(show)); });
    }
    const auto bold_if_seen = [&seen](const SetlistTrack& track, std::string_view name) {
        const bool saw_it = std::ranges::any_of(seen, [&track](const auto& show) { return played_at(track, show); });
        return saw_it ? std::format("**{}**", name) : std::string(name);
    };

    const auto& latest = tracks.front();
    result.main_text = std::format("{} last played at {}", song,
                                   bold_if_seen(latest, lookup_concert(latest.concert_short_name)->name));
    result.main_text += latest.variant ? std::format(" `{}`. ", *latest.variant) : ".";

    /* In a spoiler channel, a setlist may be there before the first show */
    const auto counts = played.empty() ? std::string{} : describe_counts(played, seen, attended);

    if (tracks.size() == 1) {
        result.main_text += " That's the only time its played!";
        result.priors_text = counts;
        return result;
    }

    result.priors_text = "Prior lives: ";
    for (const auto& [i, track] : tracks | std::views::drop(1) | std::views::enumerate) {
        if (i > 0) {
            result.priors_text += ", ";
        }
        result.priors_text += bold_if_seen(track, tour_to_string(track.concert_short_name));
        if (track.variant) {
            result.priors_text += std::format(" `{}`", *track.variant);
        }
    }
    result.priors_text += ".";
    if (!counts.empty()) {
        result.priors_text += " " + counts;
    }
    result.priors_text += std::format(" Frequency Rank {}", get_song_frequency_rank(song.name));
    return result;
}
