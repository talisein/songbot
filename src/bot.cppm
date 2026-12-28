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
/* What the commands run on: the Discord connection, metrics, the log, and
 * helpers for replying. It knows no command, only their base class. */
export module bot;

import std;
import dpp;
import prometheus;
import config;
import songbot.errors;
import settings;
import db_metrics;
export import posts;
export import guild_settings;

namespace std {

template<>
struct formatter<dpp::error_detail>
{
public:
    using context_type = std::format_context;

    template <class ParseContext>
    constexpr auto parse(ParseContext& ctx) -> ParseContext::iterator
    {
        auto it = ctx.begin();
        if (it != ctx.end() && *it != '}') {
            throw std::format_error("Invalid format args for dpp::error_detail.");
        }

        return it;
    }

    template <class FmtContext>
    constexpr auto format(const dpp::error_detail& ed, FmtContext& ctx) const -> FmtContext::iterator
    {
        return std::format_to(ctx.out(), ctx.locale(), "dpp::error_detail{{ code={}, field={}, object={}, reason={} }}",
                              ed.code, ed.field, ed.object, ed.reason);
    }

};


template<>
struct formatter<dpp::error_info>
{
private:
    bool dev_output = false;
public:
    using context_type = std::format_context;

    template <class ParseContext>
    constexpr auto parse(ParseContext& ctx) -> ParseContext::iterator {
        auto it = ctx.begin();
        if (it != ctx.end() && *it == 'd') {
            dev_output = true;
            ++it;
        }

        if (it != ctx.end() && *it != '}') {
            throw std::format_error("Invalid format args for dpp::error_info.");
        }

        return it;
    }

    template <class FmtContext>
    constexpr auto format(const dpp::error_info& ei, FmtContext& ctx) const -> FmtContext::iterator {
        if (dev_output) {
            return std::format_to(ctx.out(), ctx.locale(), "dpp::error_info{{ code={}, errors={}, human_readable={}, message={} }}",
                                  ei.code, std::views::all(ei.errors), ei.human_readable, ei.message);
        } else {
            return std::ranges::copy(ei.human_readable, ctx.out()).out;
        }
    }

};

} // namespace std

export struct build_version
{
    std::string_view commit;
    std::string_view message;
};

export class context;

export constexpr std::size_t AUTOCOMPLETE_MAX_CHOICES = 25UZ;

export class iface_command
{
public:
    iface_command(context& ctx, std::string_view cmd_name, std::string_view cmd_description) noexcept;

    virtual dpp::slashcommand get_command();

    virtual ~iface_command() = default;

    virtual dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) = 0;

    virtual std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) = 0;

    /* What a public post of this command with these parameters should say now, in
     * at most so many messages (at least one). Called for each pinned post every
     * hour: if a message differs from what was sent, it is edited. So the same
     * data has to give the same messages, and nothing here may ask Discord.
     *
     * No messages leaves the post as it is, which is all that commands do that
     * don't override this. */
    virtual std::vector<dpp::message> render_post(const post_parameters& parameters, std::size_t max_messages);

protected:
    context * const ctx;
    const std::string_view cmd_name;
    const std::string_view cmd_description;
};

export using command_map = std::map<std::string_view, std::unique_ptr<iface_command>>;

export class context
{
public:
    context(std::string_view config_filename, build_version version);

    const build_version version;
    bot_config config;
    std::unique_ptr<prometheus::Exposer> metric_exposer;
    std::shared_ptr<prometheus::Registry> metric_registry;

    /* Only what was posted since the start, and only with a store */
    recent_posts posted;

    channel_checks pin_checks;

    /* Whether update_pins() is running */
    std::atomic<bool> updating_pins = false;

    /* The edits that Discord refused, as message ID and content hash, so as not
     * to try the same again. Only for update_pins(). */
    std::map<std::uint64_t, std::uint64_t> refused_edits;

    /* Of the store, if there is one. Before it, because it has to outlive it. */
    std::unique_ptr<db_metrics> store_metrics;

    /* If a database is configured and usable. Before bot, because the bot's
     * threads use it until they are gone. */
    std::optional<settings_store> store;

    std::unique_ptr<dpp::cluster> bot;

    /* Whether commands can use the settings in the store. Not with a public
     * key: interactions then come by HTTP, and D++ needs the reply before a
     * command first waits for anything. */
    bool has_settings() const { return store.has_value() && !config.public_key; }

    /* By name. Fill this before starting the bot. */
    command_map commands;

    std::default_random_engine rng_engine;
    std::uniform_int_distribution<std::uint64_t> key_dist;
    std::string keygen() {
        return std::to_string(key_dist(rng_engine));
    }

    template<auto severity, typename... Args>
    void log(Args&&... args);

    template<typename... Args>
    void log_error(std::format_string<Args...> fmt, Args&&... args);

    template<typename... Args>
    void log_info(std::format_string<Args...> fmt, Args&&... args);

    template<typename... Args>
    void log_debug(std::format_string<Args...> fmt, Args&&... args);

    template<typename... Args>
    void log_warning(std::format_string<Args...> fmt, Args&&... args);

    dpp::task<void> notify_owner_shutdown(std::string_view signame);
private:
    void setup_metrics();
    void setup_bot();
    void setup_store();
    void update_connection_metrics();
    void update_store_metrics();

    dpp::task<void> on_ready(const dpp::ready_t& event);
    dpp::task<void> on_slashcommand(const dpp::slashcommand_t& event);
    void on_autocomplete(const dpp::autocomplete_t& event);
    dpp::task<void> on_channel_pins_update(const dpp::channel_pins_update_t& event);
    dpp::task<void> check_pins(dpp::snowflake channel_id);
    dpp::task<void> on_message_delete(const dpp::message_delete_t& event);
    dpp::task<void> on_message_delete_bulk(const dpp::message_delete_bulk_t& event);
    dpp::task<void> forget_message(dpp::snowflake id);
    dpp::job update_pins();
    dpp::job expire_records();
    dpp::job count_settings();
    dpp::job check_database();
    dpp::task<bool> update_message(dpp::message message, const post_message& sent, dpp::snowflake channel_id);

public:
    prometheus::Family<prometheus::Counter>* slashcommand_counter;
    prometheus::Counter* slashcommand_unknown_counter;
    prometheus::Family<prometheus::Counter>* autocompletion_counter;
    prometheus::Counter* ac_unknown_counter;

    prometheus::Family<prometheus::Histogram>* autocomplete_latency;

    prometheus::Family<prometheus::Gauge>* netns_snmp;
    prometheus::Family<prometheus::Gauge>* gateway_socket;
    /* What gateway_socket held last time, keyed {shard, field}, so a field
     * that disappears (the socket closed) is removed instead of going stale */
    std::map<std::pair<std::string, std::string>, prometheus::Gauge*> gateway_socket_gauges;
};

template<auto severity, typename... Args>
void
context::log(Args&&... args)
{
    bot->log(severity, std::format(std::forward<Args>(args)...));
}

template<typename... Args>
void
context::log_error(std::format_string<Args...> fmt, Args&&... args)
{
    log<dpp::ll_error>(std::move(fmt), std::forward<Args>(args)...);
}

template<typename... Args>
void
context::log_info(std::format_string<Args...> fmt, Args&&... args)
{
    log<dpp::ll_info>(std::move(fmt), std::forward<Args>(args)...);
}

template<typename... Args>
void
context::log_debug(std::format_string<Args...> fmt, Args&&... args)
{
    log<dpp::ll_debug>(std::move(fmt), std::forward<Args>(args)...);
}

template<typename... Args>
void
context::log_warning(std::format_string<Args...> fmt, Args&&... args)
{
    log<dpp::ll_warning>(std::move(fmt), std::forward<Args>(args)...);
}

/* Whether the user may have a reply posted to the channel: the owner, anyone
 * in a DM, and in a server who may pin messages */
export bool can_post_publicly(const dpp::slashcommand_t& event, const context& ctx);

/* Whether the user may change the settings of the server that this is in: the
 * owner of the bot, and who may manage channels */
export bool can_configure(const dpp::interaction_create_t& event, const context& ctx);

/* Whether spoilers are fine in the channel: it, the channel of the thread, or
 * its category is one of the server's spoiler channels. If in doubt, no. */
export dpp::task<bool> co_spoilers_ok(const dpp::interaction_create_t& event, context* ctx);

/* The only way that a command should change a setting, because it records
 * who changed what. Without a value, the setting is erased. Only call it if
 * has_settings(). */
export dpp::task<std::expected<void, std::error_code>>
co_change_setting(const dpp::interaction_create_t& event, context* ctx, setting_scope scope, dpp::snowflake owner,
                  std::string key, std::optional<std::string> value);

/* Of all that Discord shows of it. For a message not sent yet: once it has an ID
 * or a channel, the hash is another. */
export std::uint64_t content_hash(const dpp::message& message);

/* Awaits a reply, and logs and counts how it went */
export template <typename Awaitable>
dpp::task<std::expected<void, std::error_code>>
handle_reply(Awaitable&& awaitable, context* ctx, prometheus::Counter* success_counter, prometheus::Counter* failure_counter, std::source_location src = std::source_location::current()) {
  if (auto conf = co_await awaitable; conf.is_error())
  {
    if (failure_counter) failure_counter->Increment();
    ctx->log_error("{}:{} reply error: {:d}", src.function_name(), src.line(), conf.get_error());
    co_return std::unexpected(songbot_error::reply_failure);
  }
  if (success_counter) success_counter->Increment();
  co_return {};
}

/* Replies with the first message and follows up with the rest */
export template<typename Event>
dpp::task<std::expected<void, std::error_code>>
reply_and_followup(const Event& event, std::ranges::forward_range auto&& rng, context* ctx)
    requires std::same_as<std::ranges::range_value_t<decltype(rng)>, dpp::message>
{
    /* Nothing to send; an empty setlist yields no messages */
    if (std::ranges::empty(rng)) {
        co_return std::unexpected(songbot_error::setlist_not_populated);
    }
    if (auto e = co_await handle_reply(event.co_reply(*std::ranges::begin(rng)), ctx, nullptr, nullptr);
        !e.has_value())
    {
        co_return e;
    }
    for (const auto& msg : rng | std::views::drop(1)) {
        auto e = co_await handle_reply(event.co_follow_up(msg), ctx, nullptr, nullptr);
        if (!e.has_value()) {
            co_return e;
        }
    }
    co_return {};
}

/* Replies with the first message, follows up with the rest, and remembers them
 * as a post of the command, to be stored if somebody pins one. The parameters
 * should be enough to write the post again. The counters may be null. */
export dpp::task<std::expected<void, std::error_code>>
post_publicly(const dpp::interaction_create_t& event, std::vector<dpp::message> messages, context* ctx,
              std::string_view command, post_parameters parameters,
              prometheus::Counter* success_counter, prometheus::Counter* failure_counter);

/* A reply with Next and Previous buttons until nobody has used them for five
 * minutes. make_page gets the index to start from. */
export template<std::invocable<std::size_t> MakePageFn>
    requires std::convertible_to<std::invoke_result_t<MakePageFn, std::size_t>, std::string>
dpp::task<std::expected<void, std::error_code>>
run_paged_widget(
    const dpp::slashcommand_t& event,
    context* ctx,
    std::size_t total_count,
    std::size_t step,
    MakePageFn&& make_page,
    prometheus::Counter* success_counter,
    prometheus::Counter* failure_counter)
{
    const auto next_key = ctx->keygen();
    const auto prev_key = ctx->keygen();
    std::size_t start_idx = 0;

    auto make_msg = [&](bool include_buttons) {
        auto msg = dpp::message()
            .set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral)
            .suppress_embeds(true);
        auto action_row = dpp::component().set_type(dpp::cot_action_row);
        if (start_idx > 0)
            action_row.add_component_v2(dpp::component().set_type(dpp::cot_button)
                .set_style(dpp::cos_primary)
                .set_label(std::format("Prev {}", step))
                .set_id(prev_key));
        if ((start_idx + step) < total_count)
            action_row.add_component_v2(dpp::component().set_type(dpp::cot_button)
                .set_style(dpp::cos_primary)
                .set_label(std::format("Next {}", step))
                .set_id(next_key));
        msg.add_component_v2(dpp::component().set_type(dpp::cot_text_display)
            .set_content(std::string(make_page(start_idx))));
        /* Discord refuses an empty row */
        if (include_buttons && !action_row.components.empty())
            msg.add_component_v2(action_row);
        return msg;
    };

    if (auto e = co_await handle_reply(event.co_reply(make_msg(true)), ctx, nullptr, failure_counter); !e)
        co_return e;

    do {
        auto result = co_await dpp::when_any{
            event.owner->co_sleep(5 * 60),
            event.owner->on_button_click.when([next_key, prev_key](const auto& click) {
                return click.custom_id == next_key || click.custom_id == prev_key;
            })};
        if (result.index() == 0) {
            co_return co_await handle_reply(
                event.co_edit_original_response(make_msg(false)), ctx, success_counter, failure_counter);
        } else {
            const auto& click = result.template get<1>();
            if (click.custom_id == next_key)
                start_idx = std::clamp(std::saturating_add(start_idx, step), 0UZ, std::saturating_sub(total_count, 1UZ));
            else
                start_idx = std::saturating_sub(start_idx, step);
            if (auto e = co_await handle_reply(
                    click.co_reply(dpp::ir_deferred_update_message, dpp::message{}), ctx, nullptr, failure_counter); !e)
                co_return e;
            if (auto e = co_await handle_reply(
                    event.co_edit_original_response(make_msg(true)), ctx, nullptr, failure_counter); !e)
                co_return e;
        }
    } while (true);
}
