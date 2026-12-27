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

    /* As many as a select menu of Discord's can have */
    constexpr std::size_t max_spoiler_channels = 25;

    /* The settings of a server, to see and to change */
    class config_command : public iface_command
    {
    public:
        explicit config_command(context& ctx) noexcept;

        dpp::slashcommand get_command() override;
        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
    };

    /* Without the channels that were deleted, as far as the cache knows */
    channel_set
    existing_channels(channel_set channels, dpp::snowflake guild_id)
    {
        const auto* guild = dpp::find_guild(guild_id);
        if (guild && !guild->channels.empty()) {
            std::erase_if(channels, [](std::uint64_t id) { return !dpp::find_channel(id); });
        }
        return channels;
    }

    dpp::component
    text(std::string content)
    {
        return dpp::component().set_type(dpp::cot_text_display).set_content(std::move(content));
    }

    dpp::component
    channel_picker(const channel_set& channels, const std::string& id)
    {
        auto picker = dpp::component()
            .set_type(dpp::cot_channel_selectmenu)
            .set_id(id)
            .set_placeholder("No spoiler channels")
            .set_min_values(0)
            .set_max_values(max_spoiler_channels);
        for (const auto type : {dpp::CHANNEL_TEXT, dpp::CHANNEL_ANNOUNCEMENT, dpp::CHANNEL_VOICE, dpp::CHANNEL_STAGE,
                                dpp::CHANNEL_FORUM, dpp::CHANNEL_MEDIA, dpp::CHANNEL_CATEGORY}) {
            picker.add_channel_type(type);
        }
        for (const auto channel : channels | std::views::take(max_spoiler_channels)) {
            picker.add_default_value(channel, dpp::cdt_channel);
        }
        return picker;
    }

    /* Without the ID of a picker, only what is set */
    dpp::message
    settings_message(const channel_set& channels, const std::optional<std::string>& picker_id, std::string_view note = {})
    {
        auto list = channels
            | std::views::transform([](std::uint64_t id) { return std::format("<#{}>", id); })
            | std::views::join_with(", "sv)
            | std::ranges::to<std::string>();

        auto message = dpp::message().set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral);
        message.add_component_v2(text("## Settings of this server"));
        message.add_component_v2(text(std::format(
            "### Spoiler channels\n"
            "Where spoilers are fine: `/last`, `/lastp` and `/producer` include tours that are still running, and "
            "setlists have no spoiler cover. A category counts for all its channels.\n"
            "Now: {}", list.empty() ? "none"s : list)));
        if (picker_id) {
            message.add_component_v2(
                dpp::component().set_type(dpp::cot_action_row).add_component_v2(channel_picker(channels, *picker_id)));
            message.add_component_v2(text("-# Changes are saved when you close the menu."));
        }
        if (!note.empty()) {
            message.add_component_v2(text(std::string(note)));
        }
        return message;
    }
}

config_command::config_command(context& ctx) noexcept :
    iface_command(ctx, "config", "Settings of this server, for those who manage its channels")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "config"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "config"}, {"result", "failure"}});
}

dpp::slashcommand
config_command::get_command()
{
    /* Everybody sees it: if Discord hid it from those without the permission,
     * that would include the owner of the bot */
    auto cmd = iface_command::get_command();
    cmd.set_interaction_contexts({dpp::interaction_context_type::itc_guild});
    return cmd;
}

dpp::task<std::expected<void, std::error_code>>
config_command::on_slashcommand(const dpp::slashcommand_t event)
{
    std::string refusal;
    if (!can_configure(event, *ctx)) {
        refusal = "Only those who can manage this server's channels can change my settings.";
    } else if (!ctx->has_settings()) {
        refusal = "I'm sorry, I can't store any settings right now.";
    }
    if (!refusal.empty()) {
        const auto msg = dpp::message(refusal).set_flags(dpp::message_flags::m_ephemeral);
        co_return co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
    }

    const auto guild_id = event.command.guild_id;
    const std::string key{spoiler_channels_key};
    const auto stored = co_await ctx->store->co_get(setting_scope::guild, guild_id, key);
    if (!stored) {
        const auto msg = dpp::message("I'm sorry, I couldn't read the settings.").set_flags(dpp::message_flags::m_ephemeral);
        co_await handle_reply(event.co_reply(msg), ctx, nullptr, failure_counter);
        co_return std::unexpected(stored.error());
    }
    auto channels = existing_channels(parse_channels(stored->value_or("")), guild_id);

    const auto picker_id = ctx->keygen();
    if (auto e = co_await handle_reply(event.co_reply(settings_message(channels, picker_id)), ctx, success_counter,
                                       failure_counter); !e) {
        co_return e;
    }

    /* Discord takes edits for 15 minutes after an interaction, so the last one
     * is what the message can still be edited with */
    std::optional<dpp::select_click_t> last_pick;
    while (true) {
        auto result = co_await dpp::when_any{
            event.owner->co_sleep(5 * 60),
            event.owner->on_select_click.when([picker_id](const auto& pick) { return pick.custom_id == picker_id; })};
        if (result.index() == 0) {
            const dpp::interaction_create_t& latest = last_pick ? static_cast<const dpp::interaction_create_t&>(*last_pick)
                                                                : event;
            co_return co_await handle_reply(latest.co_edit_original_response(settings_message(channels, std::nullopt)),
                                            ctx, nullptr, failure_counter);
        }
        last_pick.emplace(result.get<1>());

        channel_set picked;
        for (const auto& value : last_pick->values) {
            picked.merge(parse_channels(value));
        }
        std::optional<std::string> value;
        if (!picked.empty()) {
            value = format_channels(picked);
        }
        std::string_view note = "Saved.";
        /* It logs both the change and a failure */
        const auto saved = co_await co_change_setting(*last_pick, ctx, setting_scope::guild, guild_id, key, value);
        if (saved) {
            channels = std::move(picked);
        } else {
            note = "I'm sorry, I couldn't save that. Nothing has changed.";
            failure_counter->Increment();
        }
        if (auto e = co_await handle_reply(
                last_pick->co_reply(dpp::ir_update_message, settings_message(channels, picker_id, note)), ctx, nullptr,
                failure_counter); !e) {
            co_return e;
        }
    }
}

std::expected<dpp::interaction_response, std::error_code>
config_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(songbot_error::autocomplete_no_focused_option);
}

std::unique_ptr<iface_command>
make_config_command(context& ctx)
{
    return std::make_unique<config_command>(ctx);
}
