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
module settings_db;

import std;
import sqlite_orm;

using namespace sqlite_orm;

namespace
{
    /* A row per setting, so that a new setting needs no new column. sqlite_orm
     * takes the columns from the members. It does not notice a changed type. */
    struct [[= "setting"_orm_name]] setting_row
    {
        int scope;
        /* A snowflake. SQLite has no unsigned integers. */
        std::int64_t owner_id;
        std::string key;
        std::string value;
    };

    /* Who changed a setting. The only table that says who somebody is: the
     * privacy policy says what is in it, and for how long. */
    struct [[= "setting_change"_orm_name]] setting_change_row
    {
        std::int64_t id;
        std::int64_t changed_at; // Unix time
        int scope;
        std::int64_t owner_id;
        std::string key;
        std::optional<std::string> old_value;
        std::optional<std::string> new_value;
        std::int64_t user_id;
        std::string username;
        std::int64_t channel_id;
    };

    /* What a command posted in public. A post is only stored once one of its
     * messages is pinned. */
    struct [[= "post"_orm_name]] post_row
    {
        /* That of its first message when it was stored */
        std::int64_t id;
        std::string command;
        std::string parameters;
        std::int64_t channel_id;
        std::int64_t guild_id;
    };

    struct [[= "post_message"_orm_name]] post_message_row
    {
        std::int64_t message_id;
        std::int64_t post_id;
        int number;
        bool pinned;
        std::optional<std::int64_t> content_hash;
    };

    std::optional<std::int64_t> to_column(std::optional<std::uint64_t> hash)
    {
        return hash.transform([](std::uint64_t h) { return static_cast<std::int64_t>(h); });
    }

    /* For another process holding the file, such as the backup */
    constexpr int busy_timeout_ms = 5000;

    constexpr int synchronous_full = 2;

    auto open_storage(const std::string& path)
    {
        return make_storage(path, connection_control{.open_forever = true},
                            make_table<setting_row>(primary_key(
                                &setting_row::scope, &setting_row::owner_id, &setting_row::key)),
                            make_table<setting_change_row>(primary_key(&setting_change_row::id)),
                            make_table<post_row>(primary_key(&post_row::id)),
                            make_table<post_message_row>(
                                primary_key(&post_message_row::message_id),
                                foreign_key(&post_message_row::post_id).references(&post_row::id)));
    }

    /* All of them: there are only as many as were ever pinned */
    std::vector<post> read_posts(auto& storage)
    {
        std::map<std::int64_t, std::vector<post_message>> messages;
        for (const auto& row : storage.template get_all<post_message_row>(order_by(&post_message_row::number))) {
            messages[row.post_id].push_back(
                {static_cast<std::uint64_t>(row.message_id), row.number, row.pinned,
                 row.content_hash.transform([](std::int64_t h) { return static_cast<std::uint64_t>(h); })});
        }
        std::vector<post> posts;
        for (auto& row : storage.template get_all<post_row>()) {
            posts.push_back({std::move(row.command), std::move(row.parameters),
                             static_cast<std::uint64_t>(row.channel_id), static_cast<std::uint64_t>(row.guild_id),
                             std::move(messages[row.id])});
        }
        return posts;
    }

    constexpr bool keeps_data(sync_schema_result r)
    {
        /* Not a list of the bad ones: a result that is new to us isn't safe */
        return r == sync_schema_result::already_in_sync ||
            r == sync_schema_result::new_table_created ||
            r == sync_schema_result::new_columns_added;
    }
}

struct settings_db::impl
{
    decltype(open_storage({})) storage;
};

settings_db::settings_db(const std::filesystem::path& path) :
    p(new impl{open_storage(path.string())})
{
    auto& storage = p->storage;
    storage.pragma.busy_timeout(busy_timeout_ms);

    for (const auto& [table, result] : storage.sync_schema_simulate(true)) {
        if (!keeps_data(result)) {
            throw std::runtime_error(std::format(
                "{}: table {} is not as this version expects, and updating it would lose data",
                path.string(), table));
        }
    }

    /* Readers and the writer don't block each other */
    storage.pragma.journal_mode(journal_mode::WAL);
    /* With WAL, anything less can lose the last writes in a power cut */
    storage.pragma.synchronous(synchronous_full);

    storage.sync_schema(true);
}

settings_db::~settings_db() = default;

std::optional<std::string>
settings_db::get(setting_scope scope, std::uint64_t owner_id, const std::string& key)
{
    auto row = p->storage.get_optional<setting_row>(
        std::to_underlying(scope), static_cast<std::int64_t>(owner_id), key);
    return std::move(row).transform([](setting_row&& r) { return std::move(r.value); });
}

std::map<std::string, std::string>
settings_db::get_all(setting_scope scope, std::uint64_t owner_id)
{
    auto rows = p->storage.get_all<setting_row>(
        where(c(&setting_row::scope) == std::to_underlying(scope) and
              c(&setting_row::owner_id) == static_cast<std::int64_t>(owner_id)));
    std::map<std::string, std::string> settings;
    for (auto& row : rows) {
        settings.emplace(std::move(row.key), std::move(row.value));
    }
    return settings;
}

void
settings_db::set(setting_scope scope, std::uint64_t owner_id, std::string key, std::string value)
{
    p->storage.replace(setting_row{
        std::to_underlying(scope), static_cast<std::int64_t>(owner_id), std::move(key), std::move(value)});
}

bool
settings_db::erase(setting_scope scope, std::uint64_t owner_id, const std::string& key)
{
    p->storage.remove<setting_row>(std::to_underlying(scope), static_cast<std::int64_t>(owner_id), key);
    return p->storage.changes() > 0;
}

std::optional<std::string>
settings_db::change(setting_scope scope, std::uint64_t owner_id, const std::string& key,
                    std::optional<std::string> value, setting_author by, std::chrono::sys_seconds now)
{
    auto transaction = p->storage.transaction_guard();
    auto previous = get(scope, owner_id, key);
    if (previous == value) {
        return previous;
    }
    if (value) {
        set(scope, owner_id, key, *value);
    } else {
        erase(scope, owner_id, key);
    }
    /* SQLite picks the ID */
    p->storage.insert(setting_change_row{
        0, now.time_since_epoch().count(), std::to_underlying(scope), static_cast<std::int64_t>(owner_id), key,
        previous, std::move(value), static_cast<std::int64_t>(by.user_id), std::move(by.username),
        static_cast<std::int64_t>(by.channel_id)});
    transaction.commit();
    return previous;
}

int
settings_db::erase_changes_before(std::chrono::sys_seconds time)
{
    p->storage.remove_all<setting_change_row>(
        where(c(&setting_change_row::changed_at) < std::int64_t{time.time_since_epoch().count()}));
    return p->storage.changes();
}

pin_changes
settings_db::set_pins(std::uint64_t channel_id, const std::set<std::uint64_t>& pinned, const std::vector<post>& recent)
{
    auto& storage = p->storage;
    pin_changes changes;
    auto transaction = storage.transaction_guard();

    for (const auto& known : posts_in(channel_id)) {
        for (const auto& message : known.messages) {
            const bool now = pinned.contains(message.id);
            if (now != message.pinned) {
                auto row = storage.get<post_message_row>(static_cast<std::int64_t>(message.id));
                row.pinned = now;
                storage.update(row);
                ++(now ? changes.pinned : changes.unpinned);
            }
        }
    }

    const auto is_pinned = [&](const post_message& m) { return pinned.contains(m.id); };
    const auto is_stored = [&](const post_message& m) {
        return storage.get_optional<post_message_row>(static_cast<std::int64_t>(m.id)).has_value();
    };
    for (const auto& r : recent) {
        if (r.channel_id != channel_id || std::ranges::none_of(r.messages, is_pinned) ||
            std::ranges::any_of(r.messages, is_stored)) {
            continue;
        }
        const auto post_id = static_cast<std::int64_t>(r.messages.front().id);
        /* replace() because insert() leaves the primary key to SQLite */
        storage.replace(post_row{post_id, r.command, r.parameters, static_cast<std::int64_t>(r.channel_id),
                                 static_cast<std::int64_t>(r.guild_id)});
        for (const auto& message : r.messages) {
            const bool now = is_pinned(message);
            storage.replace(post_message_row{static_cast<std::int64_t>(message.id), post_id, message.number, now,
                                             to_column(message.content_hash)});
            changes.pinned += now;
        }
    }

    transaction.commit();
    return changes;
}

bool
settings_db::set_content_hash(std::uint64_t message_id, std::uint64_t hash)
{
    auto row = p->storage.get_optional<post_message_row>(static_cast<std::int64_t>(message_id));
    if (!row) {
        return false;
    }
    row->content_hash = to_column(hash);
    p->storage.update(*row);
    return true;
}

bool
settings_db::erase_message(std::uint64_t message_id)
{
    auto& storage = p->storage;
    const auto id = static_cast<std::int64_t>(message_id);

    const auto row = storage.get_optional<post_message_row>(id);
    if (!row) {
        return false;
    }
    auto transaction = storage.transaction_guard();
    storage.remove<post_message_row>(id);
    if (storage.count<post_message_row>(where(c(&post_message_row::post_id) == row->post_id)) == 0) {
        storage.remove<post_row>(row->post_id);
    }
    transaction.commit();
    return true;
}

std::vector<post>
settings_db::posts_in(std::uint64_t channel_id)
{
    auto posts = read_posts(p->storage);
    std::erase_if(posts, [&](const post& r) { return r.channel_id != channel_id; });
    return posts;
}

std::vector<post>
settings_db::pinned_posts()
{
    auto posts = read_posts(p->storage);
    std::erase_if(posts, [](const post& r) { return !std::ranges::contains(r.messages, true, &post_message::pinned); });
    return posts;
}
