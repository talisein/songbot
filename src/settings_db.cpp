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

    /* Who changed a setting. The only table with usernames: the privacy policy
     * says what is in it, and for how long. */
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

    /* A show that a user attended. That says where they were on a date, so there
     * is nothing here that isn't needed. */
    struct [[= "attendance"_orm_name]] attendance_row
    {
        std::int64_t user_id;
        std::string show_key;
    };

    /* That a user had their data erased, for when a backup from before it is
     * restored */
    struct [[= "erasure"_orm_name]] erasure_row
    {
        std::int64_t user_id;
        std::int64_t erased_at; // Unix time
        /* If the posts pinned in the user's direct messages were erased too */
        std::optional<std::int64_t> dm_channel_id;
        /* Set by hand after restoring a backup, to erase again */
        bool redo;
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

    std::optional<std::int64_t> to_column(std::optional<std::uint64_t> value)
    {
        return value.transform([](std::uint64_t v) { return static_cast<std::int64_t>(v); });
    }

    /* For another process holding the file, such as the backup */
    constexpr int busy_timeout_ms = 5000;

    constexpr int synchronous_full = 2;

    /* SQLITE_CORRUPT and SQLITE_NOTADB, which are macros */
    constexpr int sqlite_corrupt = 11;
    constexpr int sqlite_notadb = 26;

    auto open_storage(const std::string& path)
    {
        return make_storage(path, connection_control{.open_forever = true},
                            make_table<setting_row>(primary_key(
                                &setting_row::scope, &setting_row::owner_id, &setting_row::key)),
                            make_table<setting_change_row>(primary_key(&setting_change_row::id)),
                            make_table<attendance_row>(primary_key(
                                &attendance_row::user_id, &attendance_row::show_key)),
                            make_table<erasure_row>(primary_key(&erasure_row::user_id, &erasure_row::erased_at)),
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

    /* The posts in the direct messages with a user */
    auto posts_in_dm(std::int64_t channel_id)
    {
        return where(c(&post_row::channel_id) == channel_id and c(&post_row::guild_id) == std::int64_t{0});
    }

    user_data count_user_data(auto& storage, std::int64_t user_id, std::optional<std::int64_t> dm_channel_id)
    {
        return {.shows = storage.template count<attendance_row>(where(c(&attendance_row::user_id) == user_id)),
                .settings = storage.template count<setting_row>(
                    where(c(&setting_row::scope) == std::to_underlying(setting_scope::user) and
                          c(&setting_row::owner_id) == user_id)),
                .posts = dm_channel_id ? storage.template count<post_row>(posts_in_dm(*dm_channel_id)) : 0};
    }

    /* In the caller's transaction */
    void erase_user_data(auto& storage, std::int64_t user_id, std::optional<std::int64_t> dm_channel_id)
    {
        storage.template remove_all<attendance_row>(where(c(&attendance_row::user_id) == user_id));
        storage.template remove_all<setting_row>(
            where(c(&setting_row::scope) == std::to_underlying(setting_scope::user) and
                  c(&setting_row::owner_id) == user_id));
        if (dm_channel_id) {
            for (const auto& row : storage.template get_all<post_row>(posts_in_dm(*dm_channel_id))) {
                storage.template remove_all<post_message_row>(where(c(&post_message_row::post_id) == row.id));
                storage.template remove<post_row>(row.id);
            }
        }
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
    /* Not the pragma: sqlite_orm writes its number in the global locale, as "5,000" */
    storage.busy_timeout(busy_timeout_ms);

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

    auto transaction = storage.transaction_guard();
    for (auto& row : storage.get_all<erasure_row>(where(c(&erasure_row::redo) == true))) {
        erase_user_data(storage, row.user_id, row.dm_channel_id);
        row.redo = false;
        storage.update(row);
    }
    transaction.commit();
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

std::set<std::string>
settings_db::attended(std::uint64_t user_id)
{
    std::set<std::string> keys;
    for (auto& row : p->storage.get_all<attendance_row>(
             where(c(&attendance_row::user_id) == static_cast<std::int64_t>(user_id)))) {
        keys.insert(std::move(row.show_key));
    }
    return keys;
}

attendance_changes
settings_db::set_attended(std::uint64_t user_id, const std::set<std::string>& present,
                          const std::vector<std::string>& absent)
{
    const auto id = static_cast<std::int64_t>(user_id);
    attendance_changes changes;
    auto transaction = p->storage.transaction_guard();
    for (const auto& key : absent) {
        p->storage.remove<attendance_row>(id, key);
        changes.removed += p->storage.changes();
    }
    for (const auto& key : present) {
        if (!p->storage.get_optional<attendance_row>(id, key)) {
            p->storage.replace(attendance_row{id, key});
            ++changes.added;
        }
    }
    transaction.commit();
    return changes;
}

user_data
settings_db::stored_about(std::uint64_t user_id, std::optional<std::uint64_t> dm_channel_id)
{
    return count_user_data(p->storage, static_cast<std::int64_t>(user_id), to_column(dm_channel_id));
}

user_data
settings_db::erase_user(std::uint64_t user_id, std::optional<std::uint64_t> dm_channel_id, std::chrono::sys_seconds now)
{
    const auto id = static_cast<std::int64_t>(user_id);
    const auto dm = to_column(dm_channel_id);
    auto transaction = p->storage.transaction_guard();
    const auto erased = count_user_data(p->storage, id, dm);
    erase_user_data(p->storage, id, dm);
    p->storage.replace(erasure_row{id, now.time_since_epoch().count(), dm, false});
    transaction.commit();
    return erased;
}

int
settings_db::erase_erasures_before(std::chrono::sys_seconds time)
{
    p->storage.remove_all<erasure_row>(
        where(c(&erasure_row::erased_at) < std::int64_t{time.time_since_epoch().count()}));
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

settings_counts
settings_db::count_settings()
{
    const auto count_scope = [this](setting_scope scope) {
        const auto in_scope = where(c(&setting_row::scope) == std::to_underlying(scope));
        return scope_counts{
            .settings = p->storage.count<setting_row>(in_scope),
            .owners = p->storage.select(count(distinct(&setting_row::owner_id)), in_scope).at(0)};
    };
    return {.user = count_scope(setting_scope::user), .guild = count_scope(setting_scope::guild)};
}

std::vector<std::string>
settings_db::quick_check()
{
    try {
        auto found = p->storage.pragma.quick_check();
        if (found == std::vector<std::string>{"ok"}) {
            found.clear();
        }
        return found;
    } catch (const std::system_error& e) {
        /* With enough damage, the check itself fails */
        if (e.code() == sqlite_errc(sqlite_corrupt) || e.code() == sqlite_errc(sqlite_notadb)) {
            return {e.what()};
        }
        throw;
    }
}
