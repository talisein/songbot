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

module bot;

import std;
import dpp;
import prometheus;
import songbot.errors;
import settings;

iface_command::iface_command(context& ctx, std::string_view cmd_name, std::string_view cmd_description) noexcept :
    ctx(&ctx),
    cmd_name(cmd_name),
    cmd_description(cmd_description)
{
}

dpp::slashcommand
iface_command::get_command()
{
    auto cmd = dpp::slashcommand(std::string(cmd_name), std::string(cmd_description), ctx->bot->me.id);
    std::vector<dpp::interaction_context_type> contexts {
        dpp::interaction_context_type::itc_guild,
        dpp::interaction_context_type::itc_bot_dm,
        dpp::interaction_context_type::itc_private_channel
    };
    cmd.set_interaction_contexts(contexts);
    return cmd;
}

std::vector<dpp::message>
iface_command::render_post(const post_parameters&, std::size_t)
{
    return {};
}

std::uint64_t
content_hash(const dpp::message& message)
{
    auto hash = hash_content(message.build_json());
    for (const auto& file : message.file_data) {
        hash = hash_content(file.content, hash_content(file.name, hash));
    }
    return hash;
}

namespace
{
    bool
    is_owner(const dpp::interaction_create_t& event, const context& ctx)
    {
        return ctx.config.owner_id && event.command.usr.id == *ctx.config.owner_id;
    }

    /* In the channel. Administrators have them all. */
    bool
    has_permission(const dpp::interaction_create_t& event, std::uint64_t permission)
    {
        const auto& permissions = event.command.resolved.member_permissions;
        const auto it = permissions.find(event.command.usr.id);
        return it != permissions.end() && it->second.can(permission);
    }
}

bool
can_post_publicly(const dpp::slashcommand_t& event, const context& ctx)
{
    return is_owner(event, ctx) || !event.command.guild_id || has_permission(event, dpp::p_pin_messages);
}

bool
can_configure(const dpp::interaction_create_t& event, const context& ctx)
{
    return event.command.guild_id && (is_owner(event, ctx) || has_permission(event, dpp::p_manage_channels));
}

dpp::task<bool>
co_spoilers_ok(const dpp::interaction_create_t& event, context* ctx)
{
    const auto guild_id = event.command.guild_id;
    if (!guild_id || !ctx->has_settings()) {
        co_return false;
    }
    const auto setting = co_await ctx->store->co_get(setting_scope::guild, guild_id, std::string(spoiler_channels_key));
    if (!setting) {
        ctx->log_error("Couldn't read the spoiler channels of guild {}: {}", guild_id.str(), setting.error().message());
        co_return false;
    }
    const auto channels = parse_channels(setting->value_or(""));
    if (channels.empty()) {
        co_return false;
    }

    if (channels.contains(event.command.channel_id)) {
        co_return true;
    }
    /* From a thread to its channel to its category. Discord sends the first
     * parent along; a thread may not be in the cache. */
    dpp::snowflake parent = event.command.channel.parent_id;
    if (!parent) {
        if (const auto* channel = dpp::find_channel(event.command.channel_id)) {
            parent = channel->parent_id;
        }
    }
    constexpr int max_parents = 2;
    for (int i = 0; i < max_parents && parent; ++i) {
        if (channels.contains(parent)) {
            co_return true;
        }
        const auto* channel = dpp::find_channel(parent);
        parent = channel ? channel->parent_id : dpp::snowflake{};
    }
    co_return false;
}

dpp::task<std::expected<void, std::error_code>>
co_change_setting(const dpp::interaction_create_t& event, context* ctx, setting_scope scope, dpp::snowflake owner,
                  std::string key, std::optional<std::string> value)
{
    /* Quoted and escaped, so that no value can pass for another line of the log */
    const auto quote = [](const std::optional<std::string>& v) {
        return v ? std::format("{:?}", *v) : std::string("(unset)");
    };
    const auto what = std::format("{} {} {}", scope == setting_scope::guild ? "guild" : "user", owner.str(), key);
    const auto who = std::format("{} ({}) in channel {}", event.command.usr.username, event.command.usr.id.str(),
                                 event.command.channel_id.str());

    const auto previous = co_await ctx->store->co_exchange(scope, owner, std::move(key), value);
    if (!previous) {
        ctx->log_error("Couldn't change setting: {} to {} by {}: {}", what, quote(value), who,
                       previous.error().message());
        co_return std::unexpected(previous.error());
    }
    if (*previous != value) {
        ctx->log_info("Setting changed: {} {} -> {} by {}", what, quote(*previous), quote(value), who);
    }
    co_return {};
}

namespace
{
    /* The messages of a post by their number, or nothing if Discord didn't give
     * every ID: with a gap, the numbers would be wrong */
    dpp::task<std::optional<std::vector<post_message>>>
    collect_messages(const dpp::interaction_create_t& event, std::vector<std::optional<std::uint64_t>> follow_ups)
    {
        /* Discord doesn't return the message that a reply creates */
        const auto conf = co_await event.co_get_original_response();
        if (conf.is_error() || !std::holds_alternative<dpp::message>(conf.value)) {
            co_return std::nullopt;
        }
        std::vector<post_message> messages;
        messages.push_back({std::get<dpp::message>(conf.value).id, 1});
        for (const auto& id : follow_ups) {
            if (!id) {
                co_return std::nullopt;
            }
            messages.push_back({*id, static_cast<int>(messages.size()) + 1});
        }
        co_return messages;
    }
}

dpp::task<std::expected<void, std::error_code>>
post_publicly(const dpp::interaction_create_t& event, std::vector<dpp::message> messages, context* ctx,
              std::string_view command, post_parameters parameters,
              prometheus::Counter* success_counter, prometheus::Counter* failure_counter)
{
    /* Nothing to send; an empty setlist yields no messages */
    if (messages.empty()) {
        co_return std::unexpected(songbot_error::setlist_not_populated);
    }
    if (auto e = co_await handle_reply(event.co_reply(messages.front()), ctx, nullptr, failure_counter); !e) {
        co_return e;
    }
    std::vector<std::optional<std::uint64_t>> follow_ups;
    for (const auto& message : messages | std::views::drop(1)) {
        const auto conf = co_await event.co_follow_up(message);
        if (conf.is_error()) {
            if (failure_counter) failure_counter->Increment();
            ctx->log_error("/{} follow-up error: {:d}", command, conf.get_error());
            co_return std::unexpected(songbot_error::reply_failure);
        }
        /* D++ has parsed the message in this answer, but doesn't pass it on */
        follow_ups.push_back(message_id_from(conf.http_info.body));
    }
    if (success_counter) success_counter->Increment();

    if (ctx->store) {
        auto sent = co_await collect_messages(event, std::move(follow_ups));
        if (sent) {
            for (auto&& [message, content] : std::views::zip(*sent, messages)) {
                message.content_hash = content_hash(content);
            }
            ctx->posted.add({std::string(command), format_parameters(parameters), event.command.channel_id,
                             event.command.guild_id, std::move(*sent)});
        } else {
            ctx->log_warning("/{}: no ID for a message just posted, so a pin of it won't be recorded", command);
        }
    }
    co_return {};
}
