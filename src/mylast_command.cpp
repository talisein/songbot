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
import :factories;
import :history;
import :song_card;
import bot;
import concerts;
import dpp;
import markup;
import prometheus;
import songs;
import songbot.errors;

namespace
{
    /* When the user last heard a song at the shows they recorded with /attended */
    class mylast_command : public iface_command
    {
    public:
        explicit mylast_command(context& ctx) noexcept;

        dpp::slashcommand get_command() override;
        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;

        prometheus::Counter* ac_success_counter;
        prometheus::Counter* ac_no_match_counter;
        prometheus::Counter* ac_failure_counter;

        prometheus::Histogram* autocomplete_latency;
    };

    /* The shows are those where the user heard it, the latest first */
    std::string
    describe(const Song& song, std::span<const live_event> heard)
    {
        if (heard.empty()) {
            return std::format("You haven't heard {} at any show you recorded with `/attended`.", song);
        }
        const auto& last = heard.front();
        auto text = std::format("You last heard {} at **{}** on {:%F}.", song, show_label(last),
                                std::chrono::floor<std::chrono::days>(last.start_time.get_local_time()));

        std::vector<ConcertTour> tours{last.tour};
        for (const auto& show : heard) {
            if (!std::ranges::contains(tours, show.tour)) {
                text += std::format("{}{}", tours.size() == 1 ? "\n-# Before that: " : ", ", tour_to_string(show.tour));
                tours.push_back(show.tour);
            }
        }
        if (tours.size() > 1) {
            text += '.';
        }
        return text;
    }
}

mylast_command::mylast_command(context& ctx) noexcept :
    iface_command(ctx, "mylast", "When you last heard a song live")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "mylast"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "mylast"}, {"result", "failure"}});

    ac_success_counter = &ctx.autocompletion_counter->Add({{"event", "mylast"}, {"result", "success"}});
    ac_no_match_counter = &ctx.autocompletion_counter->Add({{"event", "mylast"}, {"result", "no-match"}});
    ac_failure_counter = &ctx.autocompletion_counter->Add({{"event", "mylast"}, {"result", "failure"}});

    prometheus::Histogram::BucketBoundaries buckets {0.0001, 0.00025, 0.0005, 0.001, 0.0025, 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1.0};
    prometheus::Labels labels {{"command", "mylast"}};
    autocomplete_latency = &ctx.autocomplete_latency->Add(labels, buckets);
}

dpp::slashcommand
mylast_command::get_command()
{
    auto command = iface_command::get_command();
    auto song_opt = dpp::command_option(dpp::command_option_type::co_string, "song", "Name of song, e.g. Melt", true);
    song_opt.set_auto_complete(true);

    command.add_option(std::move(song_opt));
    return command;
}

/* Nothing here logs who it is about, or which shows: the privacy policy says so.
 * There is no spoiler to avoid, because only the user sees it, and they were there. */
dpp::task<std::expected<void, std::error_code>>
mylast_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto param = std::get<std::string>(event.get_parameter("song"));
    const auto song = resolve_song_from_param(param, ctx, find_song_by_name);
    if (!song) {
        const auto msg = dpp::message(song.error()).set_flags(dpp::message_flags::m_ephemeral);
        const auto sent = co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
        co_return std::unexpected(sent.error_or(songbot_error::no_match));
    }

    const auto attended = co_await co_attended_or_reply(event, ctx, cmd_name, success_counter, failure_counter);
    if (!attended) {
        co_return std::unexpected(attended.error());
    }
    if (!*attended) {
        co_return {};
    }

    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    auto msg = dpp::message()
        .set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral)
        .suppress_embeds(true);
    msg.add_component_v2(dpp::component()
                             .set_type(dpp::cot_text_display)
                             .set_content(describe(*song, get_attended_plays(*song, **attended, now))));
    co_return co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
}

std::expected<dpp::interaction_response, std::error_code>
mylast_command::on_autocomplete(const dpp::autocomplete_t& event)
{
    const auto start = std::chrono::steady_clock::now();
    auto res = suggest_songs(event, ctx, cmd_name);
    autocomplete_latency->Observe(std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    if (res) {
        ac_success_counter->Increment();
    } else if (res.error() == songbot_error::autocomplete_no_match) {
        ac_no_match_counter->Increment();
    } else {
        ac_failure_counter->Increment();
    }
    return res;
}

std::unique_ptr<iface_command>
make_mylast_command(context& ctx)
{
    return std::make_unique<mylast_command>(ctx);
}
