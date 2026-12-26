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

bool
can_post_publicly(const dpp::slashcommand_t& event, const context& ctx)
{
    if (ctx.config.owner_id && event.command.usr.id == *ctx.config.owner_id) {
        return true;
    }
    if (!event.command.guild_id) {
        return true;
    }
    auto it = event.command.resolved.member_permissions.find(event.command.usr.id);
    if (it == event.command.resolved.member_permissions.end()) {
        return false;
    }
    return static_cast<bool>(it->second & dpp::p_pin_messages);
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
