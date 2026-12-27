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
import bot;
import dpp;
import prometheus;
import settings;
import songbot.errors;

namespace
{
    using namespace std::literals;

    /* Deletes what is stored about the user. What that is, settings_db::erase_user()
     * knows. */
    class erase_command : public iface_command
    {
    public:
        explicit erase_command(context& ctx) noexcept;

        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
    };

    std::string
    count(int n, std::string_view one, std::string_view many)
    {
        return std::format("{} {}", n, n == 1 ? one : many);
    }

    /* As lines of a list. Posts only count in the user's direct messages. */
    std::string
    list_data(const user_data& data, bool in_dm)
    {
        auto list = std::format("- {}\n- {}\n", count(data.shows, "show you attended", "shows you attended"),
                                count(data.settings, "setting of yours", "settings of yours"));
        if (in_dm) {
            list += std::format("- {} here that you pinned\n", count(data.posts, "post", "posts"));
        }
        return list;
    }

    /* What stays, whatever the user does */
    std::string
    list_kept(bool in_dm)
    {
        std::string list =
            "- Records of changes made with `/config`: up to 30 days, to trace abuse.\n"
            "- Backups: up to about a year. If one is restored, your data is erased again.\n"
            "- For that, a record that you erased your data, with your user ID: 400 days.\n"
            "- The technical log, which has no usernames or user IDs.\n";
        if (!in_dm) {
            list += "- Which of my posts are pinned in your direct messages with me, if any. To erase that too, use this "
                    "command there.\n";
        }
        return list;
    }

    dpp::message
    make_message(std::string content)
    {
        auto message = dpp::message().set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral);
        message.add_component_v2(dpp::component().set_type(dpp::cot_text_display).set_content(std::move(content)));
        return message;
    }

    constexpr std::string_view privacy_link = "-# [Privacy policy](https://mikutime.link/bot/privacy/)";
}

erase_command::erase_command(context& ctx) noexcept :
    iface_command(ctx, "erase-my-data", "Delete what I store about you. I will ask before I do it")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "erase-my-data"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "erase-my-data"}, {"result", "failure"}});
}

/* Nothing here logs who it is about: the privacy policy says so */
dpp::task<std::expected<void, std::error_code>>
erase_command::on_slashcommand(const dpp::slashcommand_t event)
{
    if (!ctx->has_settings()) {
        const auto msg = make_message("I'm sorry, I can't get at my data right now. Please try again later, or write to the "
                                      "address in the [privacy policy](https://mikutime.link/bot/privacy/).");
        co_return co_await handle_reply(event.co_reply(msg), ctx, nullptr, failure_counter);
    }

    const auto user_id = event.command.usr.id;
    /* Only the bot's own direct messages with the user. In a group, or in those
     * with somebody else, the channel isn't the user's alone. */
    std::optional<std::uint64_t> dm_channel;
    if (event.command.context == dpp::interaction_context_type::itc_bot_dm) {
        dm_channel = event.command.channel_id;
    }

    const auto stored = co_await ctx->store->co_stored_about(user_id, dm_channel);
    if (!stored) {
        co_await handle_reply(event.co_reply(make_message("I'm sorry, I couldn't read what I store about you.")), ctx, nullptr,
                              failure_counter);
        co_return std::unexpected(stored.error());
    }

    std::string summary;
    if (stored->shows || stored->settings || stored->posts) {
        summary = std::format("## Erase your data?\nThis deletes, for good:\n{}", list_data(*stored, dm_channel.has_value()));
    } else {
        summary = "## Erase your data?\nI store nothing about you that this would delete now. If you had me store something "
                  "earlier, erasing makes sure that it doesn't come back from a backup.\n";
    }
    summary += std::format("\nThis stays:\n{}{}", list_kept(dm_channel.has_value()), privacy_link);

    const auto erase_id = ctx->keygen(), cancel_id = ctx->keygen();
    auto question = make_message(summary);
    question.add_component_v2(
        dpp::component().set_type(dpp::cot_action_row)
            .add_component_v2(dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_danger)
                                  .set_label("Erase my data").set_id(erase_id))
            .add_component_v2(dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_secondary)
                                  .set_label("Cancel").set_id(cancel_id)));
    if (auto e = co_await handle_reply(event.co_reply(question), ctx, nullptr, failure_counter); !e) {
        co_return e;
    }

    auto result = co_await dpp::when_any{
        event.owner->co_sleep(5 * 60),
        event.owner->on_button_click.when([erase_id, cancel_id](const auto& click) {
            return click.custom_id == erase_id || click.custom_id == cancel_id;
        })};
    const auto cancelled = make_message("Nothing was erased.");
    if (result.index() == 0) {
        co_return co_await handle_reply(event.co_edit_original_response(cancelled), ctx, success_counter, failure_counter);
    }
    const dpp::button_click_t click = result.get<1>();
    if (click.custom_id == cancel_id) {
        co_return co_await handle_reply(click.co_reply(dpp::ir_update_message, cancelled), ctx, success_counter, failure_counter);
    }

    if (dm_channel) {
        /* Or the next pin there would store them again */
        ctx->posted.forget_channel(*dm_channel);
    }
    const auto erased = co_await ctx->store->co_erase_user(user_id, dm_channel);
    if (!erased) {
        const auto msg = make_message("I'm sorry, that failed, and nothing was erased. Please try again later, or write to the "
                                      "address in the [privacy policy](https://mikutime.link/bot/privacy/).");
        co_await handle_reply(click.co_reply(dpp::ir_update_message, msg), ctx, nullptr, failure_counter);
        co_return std::unexpected(erased.error());
    }
    ctx->log_info("Erased a user's data");
    auto report = std::format("## Your data is erased\nDeleted:\n{}\nNot deleted:\n{}", list_data(*erased, dm_channel.has_value()),
                              list_kept(dm_channel.has_value()));
    if (dm_channel && erased->posts) {
        report += "\nThe pinned posts themselves are still here, but I no longer keep them up to date.\n";
    }
    report += privacy_link;
    co_return co_await handle_reply(click.co_reply(dpp::ir_update_message, make_message(std::move(report))), ctx,
                                    success_counter, failure_counter);
}

std::expected<dpp::interaction_response, std::error_code>
erase_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(songbot_error::autocomplete_no_focused_option);
}

std::unique_ptr<iface_command>
make_erase_command(context& ctx)
{
    return std::make_unique<erase_command>(ctx);
}
