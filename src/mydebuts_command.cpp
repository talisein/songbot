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
import bot;
import concerts;
import dpp;
import markup;
import prometheus;
import songs;

namespace
{
    /* Songs on a page */
    constexpr std::size_t step = 10;

    /* The songs that the user heard on the tour that first played them */
    class mydebuts_command : public iface_command
    {
    public:
        explicit mydebuts_command(context& ctx) noexcept;

        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
    };

    /* "Miku Expo 2025, Seoul Day 2". Unlike show_label(), it doesn't number the
     * airings of an online show. */
    std::string
    describe(const live_event& show)
    {
        const auto title = tour_title(show.tour);
        const auto name = show_name(show);
        return name == title ? name : std::format("{}, {}", title, name);
    }
}

mydebuts_command::mydebuts_command(context& ctx) noexcept :
    iface_command(ctx, "mydebuts", "Songs you heard on the tour where they debuted")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "mydebuts"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "mydebuts"}, {"result", "failure"}});
}

/* Nothing here logs who it is about, or which shows: the privacy policy says so.
 * There is no spoiler to avoid, because only the user sees it, and they were there. */
dpp::task<std::expected<void, std::error_code>>
mydebuts_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto attended = co_await co_attended_or_reply(event, ctx, cmd_name, success_counter, failure_counter);
    if (!attended) {
        co_return std::unexpected(attended.error());
    }
    if (!*attended) {
        co_return {};
    }

    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto debuts = get_attended_debuts(**attended, now);
    if (debuts.empty()) {
        const auto msg = dpp::message("None of the shows you recorded had a song that debuted on its tour.")
            .set_flags(dpp::message_flags::m_ephemeral);
        co_return co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
    }

    const auto make_page = [&debuts](std::size_t start_idx) {
        auto text = std::format("## Live debuts you attended\n{} {}\n\n", debuts.size(), debuts.size() == 1 ? "song" : "songs");
        for (const auto& [song, show] : debuts | std::views::drop(start_idx) | std::views::take(step)) {
            text += std::format("- {}\n  -# {:%F}, {}\n", song, show.start_time.get_local_time(), describe(show));
        }
        return text;
    };
    co_return co_await run_paged_widget(event, ctx, debuts.size(), step, make_page, success_counter, failure_counter);
}

std::expected<dpp::interaction_response, std::error_code>
mydebuts_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(std::make_error_code(std::errc::invalid_argument));
}

std::unique_ptr<iface_command>
make_mydebuts_command(context& ctx)
{
    return std::make_unique<mydebuts_command>(ctx);
}
