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
    constexpr std::size_t max_never_heard = 10;

    /* What the user heard at the shows they recorded with /attended */
    class mystats_command : public iface_command
    {
    public:
        explicit mystats_command(context& ctx) noexcept;

        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
        prometheus::Counter* reveal_success_counter;
        prometheus::Counter* reveal_failure_counter;
    };

    std::string
    counted(std::size_t n, std::string_view one, std::string_view many)
    {
        return std::format("{} {}", n, n == 1 ? one : many);
    }

    std::string
    describe(const attendance_stats& stats, std::string_view mention)
    {
        std::string text = std::format("## Concerts of {}\n", mention);
        text += std::format("{} in {}", counted(stats.shows, "show", "shows"), counted(stats.tours, "tour", "tours"));
        if (stats.cities) {
            text += std::format(" and {}", counted(stats.cities, "city", "cities"));
        }
        text += '\n';
        if (stats.songs_heard) {
            /* Rounded down, so that 100% is all of them */
            text += std::format("{} heard, {} different: {}% of the {} ever played live\n\n",
                                counted(stats.songs_heard, "song", "songs"), stats.different_songs,
                                100 * stats.different_songs / stats.songs_ever_played, stats.songs_ever_played);
            for (const auto& [singer, count] : stats.singers) {
                text += std::format("{} {}\n", singer_to_emoji(singer), count);
            }
            if (!stats.never_heard.empty()) {
                text += "\n**Most played songs never heard**\n";
                for (const auto& [i, plays] : stats.never_heard | std::views::take(max_never_heard) | std::views::enumerate) {
                    text += std::format("{}. `{}` {}\n", i + 1, counted(plays.shows, "show", "shows"), plays.song);
                }
            }
        }
        if (stats.spoiler_shows) {
            text += std::format("\n-# To avoid spoilers, {} counted until the tour is over.\n",
                                stats.spoiler_shows == 1 ? "1 show isn't"
                                                         : std::format("{} shows aren't", stats.spoiler_shows));
        }
        return text;
    }

    dpp::message
    make_message(const std::string& content, bool ephemeral, const std::optional<std::string>& post_button_id = std::nullopt)
    {
        auto message = dpp::message().set_flags(dpp::message_flags::m_using_components_v2).suppress_embeds(true);
        if (ephemeral) {
            message.set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral);
            message.suppress_embeds(true);
        }
        message.add_component_v2(dpp::component().set_type(dpp::cot_text_display).set_content(content));
        if (post_button_id) {
            message.add_component_v2(dpp::component()
                                         .set_type(dpp::cot_action_row)
                                         .add_component_v2(dpp::component()
                                                               .set_type(dpp::cot_button)
                                                               .set_style(dpp::cos_primary)
                                                               .set_label("Post to channel")
                                                               .set_id(*post_button_id)));
        }
        return message;
    }
}

mystats_command::mystats_command(context& ctx) noexcept :
    iface_command(ctx, "mystats", "What you heard at the concerts you attended")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "mystats"}, {"result", "success"}, {"visibility", "ephemeral"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "mystats"}, {"result", "failure"}, {"visibility", "ephemeral"}});
    reveal_success_counter = &ctx.slashcommand_counter->Add({{"command", "mystats"}, {"result", "success"}, {"visibility", "public"}});
    reveal_failure_counter = &ctx.slashcommand_counter->Add({{"command", "mystats"}, {"result", "failure"}, {"visibility", "public"}});
}

/* Nothing here logs who it is about, or which shows: the privacy policy says so */
dpp::task<std::expected<void, std::error_code>>
mystats_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto attended = co_await co_attended_or_reply(event, ctx, cmd_name, success_counter, failure_counter);
    if (!attended) {
        co_return std::unexpected(attended.error());
    }
    if (!*attended) {
        co_return {};
    }

    /* Also for the private answer, because it is what gets posted */
    const bool spoilers_ok = co_await co_spoilers_ok(event, ctx);
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto content = describe(get_attendance_stats(**attended, now, spoilers_ok), event.command.usr.get_mention());

    const auto post_id = can_post_publicly(event, *ctx) ? std::make_optional(ctx->keygen()) : std::nullopt;
    if (auto e = co_await handle_reply(event.co_reply(make_message(content, true, post_id)), ctx, success_counter,
                                       failure_counter); !e || !post_id) {
        co_return e;
    }

    auto result = co_await dpp::when_any{
        event.owner->on_button_click.when([key = *post_id](const auto& click) { return click.custom_id == key; }),
        event.owner->co_sleep(5 * 60)};
    if (result.index() != 0) {
        co_return co_await handle_reply(event.co_edit_original_response(make_message(content, true)), ctx, nullptr,
                                        failure_counter);
    }

    /* Without parameters: a pin is stored with them, and must not say who this is about */
    const dpp::button_click_t click = result.get<0>();
    if (auto e = co_await post_publicly(click, {make_message(content, false)}, ctx, cmd_name, {},
                                        reveal_success_counter, reveal_failure_counter); !e) {
        co_return e;
    }
    co_return co_await handle_reply(event.co_edit_original_response(make_message("Posted to the channel!", true)), ctx,
                                    nullptr, reveal_failure_counter);
}

std::expected<dpp::interaction_response, std::error_code>
mystats_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(std::make_error_code(std::errc::invalid_argument));
}

std::unique_ptr<iface_command>
make_mystats_command(context& ctx)
{
    return std::make_unique<mystats_command>(ctx);
}
