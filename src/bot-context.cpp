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
import songs;
import concerts;
import config;
import netstat;
import systemd;
import settings;
import db_metrics;

namespace
{
    /* A healthy shard is ACKed every ~41s; this allows for a reconnect or two */
    constexpr auto max_heartbeat_ack_age = std::chrono::minutes{3};

    /* What pinned posts should say mostly changes with the bot's data, and so with
     * a restart. This is for what changes with time, such as the spoiler cover. */
    constexpr std::chrono::seconds update_pins_interval = std::chrono::hours{1};

    constexpr std::chrono::seconds expire_records_interval = std::chrono::hours{1};

    constexpr std::chrono::seconds count_settings_interval = std::chrono::minutes{5};

    constexpr std::chrono::seconds check_database_interval = std::chrono::days{1};

    /* For a message whose post has become shorter */
    dpp::message
    continued_above()
    {
        auto message = dpp::message().set_flags(dpp::message_flags::m_using_components_v2);
        message.add_component_v2(
            dpp::component().set_type(dpp::cot_text_display).set_content("-# This part has moved to the message above."));
        return message;
    }

    /* Timers run on the cluster's event loop, as does the reconnect monitor
     * that replaces shards, so the shard list is stable during this call. */
    void
    on_healthcheck_timer(dpp::cluster& bot)
    {
        using namespace std::chrono;
        static bool stale = false;
        const auto now = system_clock::now();
        for (const auto& [id, shard] : bot.get_shards()) {
            if (!shard) {
                continue;
            }
            const auto ack_age = duration_cast<seconds>(now - system_clock::from_time_t(shard->last_heartbeat_ack));
            if (ack_age > max_heartbeat_ack_age) {
                /* Withhold WATCHDOG=1 so systemd restarts us after WatchdogSec */
                auto msg = std::format("shard {} has had no heartbeat ACK for {}", id, ack_age);
                bot.log(dpp::ll_warning, "Watchdog: " + msg);
                systemd::notify(0, ("STATUS=" + msg).c_str());
                stale = true;
                return;
            }
        }
        if (stale) {
            bot.log(dpp::ll_info, "Watchdog: heartbeat ACKs resumed");
            systemd::notify(0, "STATUS=Mikumiku Setlists is ready for interaction");
            stale = false;
        }
        systemd::notify(0, "WATCHDOG=1");
    }

    struct cerr_logger
    {
        void operator()(const dpp::log_t& log) const
        {
            if (log.severity > dpp::ll_error) {
                std::println(std::cerr, "{}: {}", dpp::utility::loglevel(log.severity), log.message);
            } else if (log.severity > dpp::ll_trace) {
                std::println("{}: {}", dpp::utility::loglevel(log.severity), log.message);
                std::cout.flush();
            }
        }
    };
}

context::context(std::string_view config_filename, build_version version) :
    version(version),
    metric_registry(std::make_shared<prometheus::Registry>()),
    rng_engine([] {
        std::random_device rd;
        std::seed_seq seq {rd(), rd(), rd(), rd()};
        return std::default_random_engine{seq};
    }())
{
    auto res = get_config(config_filename);

    if (res.has_value()) {
        config = std::move(res.value());
    } else {
        std::rethrow_exception(res.error());
    }

    setup_metrics();

    setup_bot();

    setup_store();
}

dpp::task<void> context::on_ready(const dpp::ready_t& event)
{
    if (dpp::run_once<struct register_healthcheck_timer>()) {
        systemd::notify(0, "READY=1");
        systemd::notify(0, "STATUS=Mikumiku Setlists is ready for interaction");
        if (std::uint64_t usec = 0; systemd::watchdog_enabled(0, &usec) > 0) {
            std::uint64_t sec = usec / 1000 / 1000 / 2;
            if (sec > 5) {
                log_info("Setting up watchdog timer with interval {}s", sec);
                bot->start_timer([this](dpp::timer) { on_healthcheck_timer(*bot); }, sec /* Seconds */);
            } else {
                log_info("Watchdog timer ignored for interval {}s", sec);
            }
        } else {
            log_info("Starting default watchdog timer for 15s");
            bot->start_timer([this](dpp::timer) { on_healthcheck_timer(*bot); }, 15 /* Seconds */);
        }

        update_connection_metrics();
        bot->start_timer([this](dpp::timer) { update_connection_metrics(); }, 5 /* Seconds */);

        if (store) {
            update_store_metrics();
            bot->start_timer([this](dpp::timer) { update_store_metrics(); }, 5 /* Seconds */);
            count_settings();
            bot->start_timer([this](dpp::timer) { count_settings(); }, count_settings_interval.count());
            check_database();
            bot->start_timer([this](dpp::timer) { check_database(); }, check_database_interval.count());
            update_pins();
            bot->start_timer([this](dpp::timer) { update_pins(); }, update_pins_interval.count());
            expire_records();
            bot->start_timer([this](dpp::timer) { expire_records(); }, expire_records_interval.count());
        }

        if (config.public_key) {
            bot->enable_webhook_server(config.public_key.value(), "0.0.0.0", 3939);
        }

        bot->set_presence(dpp::presence(dpp::presence_status::ps_online,
                                        dpp::activity_type::at_listening, get_random_songname(rng_engine)));

        bot->start_timer([this](const dpp::timer& timer) {
            bot->set_presence(dpp::presence(dpp::presence_status::ps_online,
                                            dpp::activity_type::at_listening, get_random_songname(rng_engine)));
        }, 60 * 5 /* Seconds */);
    }

    /* Register Commands */
    if (dpp::run_once<struct register_bot_commands>()) {
        auto cmds = std::views::values(commands) |
            std::views::transform([](auto &p) { return p->get_command(); }) |
            std::ranges::to<std::vector>();
        auto conf = co_await bot->co_global_bulk_command_create(cmds);
        if (conf.is_error()) {
            log_error("Couldn't register commands: {:d}", conf.get_error());
        } else {
            log_info("Registered {} commands", cmds.size());
        }
    }

    /* Notify owner of restart */
    if (dpp::run_once<struct notify_owner_on_restart>() && config.owner_id) {
        dpp::snowflake id { *config.owner_id };

        dpp::message msg { std::format("*Pi-pi-pi*! Mikumiku Setlists starting up! Version {} `{}` ready to chat!", version.commit, version.message) };
        auto dm_conf = co_await bot->co_direct_message_create(id, msg);
        if (dm_conf.is_error()) {
            log_error("Failed to send dm: {}", dm_conf.get_error());
        }

        auto guilds_conf = co_await bot->co_current_user_get_guilds();
        if (guilds_conf.is_error()) {
            log_error("Failed to get bot guilds: {}", guilds_conf.get_error());
            co_return;
        }

        auto map = guilds_conf.get<dpp::guild_map>();
        using namespace std::literals;
        log_info("I'm in the following guilds {}: {}",
                 map.size(),
                 std::views::values(map) | std::views::transform(&dpp::guild::name) |
                 std::views::join_with(", "sv) | std::ranges::to<std::string>());
    }

    co_return;
}

dpp::task<void>
context::notify_owner_shutdown(std::string_view signame)
{
  if (config.owner_id) {
    dpp::snowflake id { *config.owner_id };

    dpp::message msg { std::format("*Pu-pu-pu*! Mikumiku Setlists ver. {} `{}` shutting down due to SIG{}", version.commit, version.message, signame) };
    auto dm_conf = co_await bot->co_direct_message_create(id, msg);
    if (dm_conf.is_error()) {
      log_error("Failed to send dm: {}", dm_conf.get_error());
    }
  }

  log_info("cluster::shutdown()");
  bot->shutdown();
}

dpp::task<void> context::on_slashcommand(const dpp::slashcommand_t& event)
{
    auto it = commands.find(event.command.get_command_name());
    if (it == std::ranges::end(commands)) {
        log_debug("Got unexpected slashcommand for command={}",
                  event.command.get_command_name());
        slashcommand_unknown_counter->Increment();
        co_await event.co_reply("I have a bug in my programming, so I'm not sure what to say.");
        co_return;
    }

    try {
        auto res = co_await it->second->on_slashcommand(event);
        if (!res) {
            log_error("/{} failed: {}:{}", it->first, res.error().message(), res.error().value());
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* The bot is stopping. Not logged, because the cluster may be halfway
         * through its destructor. */
    }
    co_return;
}

/* When a message is pinned or unpinned, but not when a pinned one is deleted.
 * It doesn't say which. */
dpp::task<void> context::on_channel_pins_update(const dpp::channel_pins_update_t& event)
{
    const auto channel_id = event.pin_channel.id;
    if (!pin_checks.begin(channel_id)) {
        co_return;
    }
    do {
        co_await check_pins(channel_id);
    } while (pin_checks.again(channel_id));
}

/* Stores which of the bot's posts in the channel are pinned */
dpp::task<void> context::check_pins(dpp::snowflake channel_id)
{
    try {
        const auto stored = co_await store->co_posts_in(channel_id);
        if (!stored) {
            log_error("Couldn't read the posts in channel {}: {}", channel_id.str(), stored.error().message());
            co_return;
        }
        if (stored->empty() && posted.in_channel(channel_id).empty()) {
            co_return;
        }

        /* Latest first, in pages. The times are in whole seconds, so the next
         * page starts with the last second of this one again. */
        constexpr std::uint64_t page_size = 50;
        std::set<std::uint64_t> pinned;
        std::optional<std::time_t> before;
        for (bool more = true; more;) {
            const auto conf = co_await bot->co_channel_pins_get(channel_id, before, page_size);
            if (conf.is_error()) {
                log_warning("Couldn't get the pins of channel {}: {}", channel_id.str(), conf.get_error());
                co_return;
            }
            const auto page = conf.get<dpp::message_pin_map>();
            more = false;
            for (const auto& [id, pin] : page) {
                more |= pinned.insert(static_cast<std::uint64_t>(id)).second;
                before = std::min(before.value_or(pin.pinned_at + 1), pin.pinned_at + 1);
            }
            more = more && page.size() >= page_size;
        }

        /* Without the permission to read old messages, Discord says that there
         * are no pins. Getting one message needs the same permission, and is
         * refused without it. */
        if (pinned.empty()) {
            std::optional<std::uint64_t> supposed;
            for (const auto& p : *stored) {
                for (const auto& message : p.messages) {
                    if (message.pinned) {
                        supposed = message.id;
                    }
                }
            }
            if (!supposed) {
                co_return;
            }
            const auto conf = co_await bot->co_message_get(*supposed, channel_id);
            constexpr int not_found = 404;
            if (conf.is_error() && conf.http_info.status != not_found) {
                log_warning("Can't see the pins of channel {}: {}", channel_id.str(), conf.get_error());
                co_return;
            }
        }

        const auto changes = co_await store->co_set_pins(channel_id, std::move(pinned), posted.in_channel(channel_id));
        if (!changes) {
            log_error("Couldn't store the pins of channel {}: {}", channel_id.str(), changes.error().message());
        } else if (changes->pinned || changes->unpinned) {
            log_info("Channel {}: {} of my messages pinned, {} unpinned", channel_id.str(), changes->pinned,
                     changes->unpinned);
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    }
}

/* Edits the pinned posts that should say something else by now. Everything is
 * rendered from the bot's own data and compared by its hash, so if nothing has
 * changed, Discord isn't asked anything. */
dpp::job context::update_pins()
{
    if (updating_pins.exchange(true)) {
        co_return;
    }
    try {
        const auto posts = co_await store->co_pinned_posts();
        if (!posts) {
            log_error("Couldn't read the pinned posts: {}", posts.error().message());
        } else {
            int edited = 0;
            for (const auto& p : *posts) {
                const auto command = commands.find(p.command);
                const auto parameters = parse_parameters(p.parameters);
                if (command == commands.end() || !parameters) {
                    log_warning("Can't tell what a pinned post of /{} with {} should say", p.command, p.parameters);
                    continue;
                }
                const auto rendered =
                    command->second->render_post(*parameters, static_cast<std::size_t>(p.messages.back().number));
                if (rendered.empty()) {
                    continue;
                }
                /* Also those that aren't pinned: a line more in one can move
                 * another to the next */
                for (const auto& sent : p.messages) {
                    const auto index = static_cast<std::size_t>(sent.number - 1);
                    auto message = index < rendered.size() ? rendered[index] : continued_above();
                    const bool was_edited = co_await update_message(std::move(message), sent, p.channel_id);
                    edited += was_edited;
                }
            }
            if (edited) {
                log_info("Updated {} messages of pinned posts", edited);
            }
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    } catch (const std::exception& e) {
        log_error("Couldn't update the pinned posts: {}", e.what());
    }
    updating_pins = false;
}

/* Who changed a setting is only kept for setting_change_retention, and who erased
 * their data for erasure_retention */
dpp::job context::expire_records()
{
    try {
        const auto expired = co_await store->co_expire_changes();
        if (!expired) {
            log_error("Couldn't expire the records of changed settings: {}", expired.error().message());
        } else if (*expired) {
            log_info("Expired {} records of changed settings", *expired);
        }
        const auto erasures = co_await store->co_expire_erasures();
        if (!erasures) {
            log_error("Couldn't expire the records of erased data: {}", erasures.error().message());
        } else if (*erasures) {
            log_info("Expired {} records of erased data", *erasures);
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    }
}

dpp::job context::count_settings()
{
    try {
        const auto counts = co_await store->co_count_settings();
        if (!counts) {
            log_error("Couldn't count the settings: {}", counts.error().message());
        } else {
            store_metrics->set_counts(*counts);
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    }
}

dpp::job context::check_database()
{
    try {
        const auto problems = co_await store->co_quick_check();
        if (!problems) {
            /* Not a finished check, so the last one's result stays, and an alert
             * comes when that is too old. The error itself is counted. */
            log_error("Couldn't check the database: {}", problems.error().message());
            co_return;
        }
        for (const auto& problem : *problems) {
            log_error("The database is damaged: {}", problem);
        }
        store_metrics->set_quick_check(problems->empty(), std::chrono::system_clock::now());
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    }
}

/* Whether it needed an edit and got it */
dpp::task<bool>
context::update_message(dpp::message message, const post_message& sent, dpp::snowflake channel_id)
{
    const auto hash = content_hash(message);
    if (sent.content_hash == hash) {
        co_return false;
    }
    if (const auto it = refused_edits.find(sent.id); it != refused_edits.end() && it->second == hash) {
        co_return false;
    }

    message.id = sent.id;
    message.channel_id = channel_id;
    const auto conf = co_await bot->co_message_edit(message);
    if (conf.is_error()) {
        constexpr int not_found = 404, too_many_requests = 429;
        const int status = conf.http_info.status;
        log_warning("Couldn't edit message {} in channel {}: {}", message.id.str(), channel_id.str(), conf.get_error());
        if (status == not_found) {
            co_await forget_message(sent.id);
        } else if (status >= 400 && status < 500 && status != too_many_requests) {
            refused_edits.insert_or_assign(sent.id, hash);
        }
        co_return false;
    }
    if (const auto res = co_await store->co_set_content_hash(sent.id, hash); !res) {
        log_error("Couldn't store that message {} was edited: {}", message.id.str(), res.error().message());
    }
    co_return true;
}

dpp::task<void> context::forget_message(dpp::snowflake id)
{
    posted.forget(id);
    try {
        if (const auto res = co_await store->co_erase_message(id); !res) {
            log_error("Couldn't erase message {}: {}", id.str(), res.error().message());
        }
    } catch (const dpp::task_cancelled_exception&) {
        /* As in on_slashcommand */
    }
}

/* Of anybody's message: the event doesn't say whose it was */
dpp::task<void> context::on_message_delete(const dpp::message_delete_t& event)
{
    co_await forget_message(event.id);
}

dpp::task<void> context::on_message_delete_bulk(const dpp::message_delete_bulk_t& event)
{
    for (const auto id : event.deleted) {
        co_await forget_message(id);
    }
}


void context::on_autocomplete(const dpp::autocomplete_t& event)
{
    auto it = commands.find(event.name);
    if (it == std::ranges::end(commands)) {
        log_debug("Got unexpected autocomplete for for event.name={}", event.name);
        ac_unknown_counter->Increment();
        event.success();
        return;
    }

    auto resp = it->second->on_autocomplete(event);
    if (resp) {
        bot->interaction_response_create(event.command.id, event.command.token, resp.value());
    } else {
        event.success();
    }
}

void
context::setup_bot()
{
    systemd::notify(0, "STATUS=Starting Mikumiku Setlists discord bot");

    if (config.public_key) {
        bot = std::make_unique<dpp::cluster>(config.api_token, 0, dpp::NO_SHARDS);
    } else {
        bot = std::make_unique<dpp::cluster>(config.api_token);
    }

    bot->on_log(cerr_logger{});

    bot->on_slashcommand(std::bind_front<&context::on_slashcommand>(this));

    bot->on_ready(std::bind_front<&context::on_ready>(this));

    bot->on_autocomplete(std::bind_front<&context::on_autocomplete>(this));
}

/* After setup_bot(), which makes the log */
void
context::setup_store()
{
    if (!config.database) {
        log_info("No database configured, so pinned posts are not recorded");
        return;
    }
    try {
        store_metrics = std::make_unique<db_metrics>(store_operations);
        store.emplace(*config.database, [this](std::function<void()> fn) { bot->queue_work(1, std::move(fn)); },
                      store_metrics.get());
    } catch (const std::exception& e) {
        /* The setlists don't need it */
        log_error("Going on without the database {}: {}", config.database->string(), e.what());
        return;
    }
    log_info("Using the database {}", config.database->string());
    metric_exposer->RegisterCollectable(store_metrics->registry());

    bot->on_channel_pins_update(std::bind_front<&context::on_channel_pins_update>(this));
    bot->on_message_delete(std::bind_front<&context::on_message_delete>(this));
    bot->on_message_delete_bulk(std::bind_front<&context::on_message_delete_bulk>(this));
}

void
context::setup_metrics()
{
    /* TODO: Add prometeus bind address & port to config */
    systemd::notify(0, "STATUS=Starting Mikumiku Setlists prometheus endpoint");
    metric_exposer = std::make_unique<prometheus::Exposer>("0.0.0.0:3927");
    metric_exposer->RegisterCollectable(metric_registry);

    /* Compile-time static metrics */
    auto &song_counter = prometheus::BuildCounter()
        .Name("songs_total")
        .Help("Number of known live songs")
        .Register(*metric_registry);
    song_counter.Add({{"known", "compile-time"}}).Increment(songs.size());
    auto &concert_counter = prometheus::BuildCounter()
        .Name("concerts_total")
        .Help("Number of known concerts")
        .Register(*metric_registry);
    concert_counter.Add({{"known", "compile-time"}}).Increment(concerts.size());


    slashcommand_counter = &prometheus::BuildCounter()
        .Name("slashcommands_total")
        .Help("Number of slashcommands")
        .Register(*metric_registry);
    slashcommand_unknown_counter = &slashcommand_counter->Add({{"command", "unknown"}, {"result", "failure"}});

    autocompletion_counter = &prometheus::BuildCounter()
        .Name("autocompletions_total")
        .Help("Number of autocompletions")
        .Register(*metric_registry);
    ac_unknown_counter = &autocompletion_counter->Add({{"event", "unknown"}, {"result", "failure"}});


    autocomplete_latency = &prometheus::BuildHistogram()
                   .Name("autocomplete_latency_seconds")
                   .Help("autocomplete execution time in seconds")
                   .Register(*metric_registry);

    /* Gauges set from absolute values: prometheus::Counter cannot be Set */
    netns_snmp = &prometheus::BuildGauge()
        .Name("songbot_netns_snmp")
        .Help("Tcp, TcpExt and IpExt counters of the bot's network namespace, from /proc/net/snmp and /proc/net/netstat")
        .Register(*metric_registry);

    gateway_socket = &prometheus::BuildGauge()
        .Name("songbot_gateway_socket")
        .Help("D++ connection_diagnostics() per shard: heartbeat state, TCP_INFO, queue depths, OpenSSL state, "
              "and peer close_notify and refused SSL_write counts (*_total fields: all shards since start)")
        .Register(*metric_registry);
}

/* On a timer and not during a scrape. Doesn't wait for the database, so it
 * notices when that hangs. */
void
context::update_store_metrics()
{
    store_metrics->set_oldest_operation_age(store->oldest_operation_age());
    store_metrics->update_file_sizes(*config.database);
}

/* Runs on the cluster's event loop, as does every close and reconnect, so
 * each shard's socket and SSL object stay valid for the whole call. */
void
context::update_connection_metrics()
{
    for (const auto& c : netstat::read_tcp_counters()) {
        netns_snmp->Add({{"group", c.group}, {"field", c.field}}).Set(static_cast<double>(c.value));
    }

    decltype(gateway_socket_gauges) seen;
    for (const auto& [id, shard] : bot->get_shards()) {
        if (!shard) {
            continue;
        }
        const auto shard_label = std::to_string(id);
        for (const auto& [name, value] : shard->connection_diagnostics()) {
            auto* g = &gateway_socket->Add({{"shard", shard_label}, {"field", name}});
            g->Set(static_cast<double>(value));
            seen.emplace(std::pair{shard_label, name}, g);
        }
    }
    for (const auto& [key, g] : gateway_socket_gauges) {
        if (!seen.contains(key)) {
            gateway_socket->Remove(g);
        }
    }
    gateway_socket_gauges = std::move(seen);
}
