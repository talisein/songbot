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
module settings;

import std;
import dpp;
import async;
import db_worker;
import dpp_sender;
import settings_db;
import songbot.errors;

namespace
{
    /* Only std::system_error gets through db_worker with its meaning intact */
    template <class Fn>
    auto checked(Fn fn)
    {
        return [fn = std::move(fn)] mutable {
            try {
                return fn();
            } catch (const std::system_error&) {
                throw;
            } catch (...) {
                throw std::system_error(make_error_code(songbot_error::database_failure));
            }
        };
    }

    /* Doesn't compile if the name isn't in store_operations */
    consteval std::string_view op(std::string_view name)
    {
        if (!std::ranges::contains(store_operations, name)) {
            throw std::invalid_argument("add the operation to store_operations");
        }
        return name;
    }

    std::chrono::sys_seconds now_in_seconds()
    {
        return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    }
}

settings_store::settings_store(const std::filesystem::path& path, resume_fn resume, db_observer* observer) :
    db(path), worker(observer), resume(std::move(resume))
{
}

auto settings_store::co_get(setting_scope scope, dpp::snowflake owner, std::string key)
    -> result<std::optional<std::string>>
{
    return as_task(worker.run(op("get"), checked([this, scope, owner, key = std::move(key)] {
        return db.get(scope, owner, key);
    })), resume);
}

auto settings_store::co_get_all(setting_scope scope, dpp::snowflake owner)
    -> result<std::map<std::string, std::string>>
{
    return as_task(worker.run(op("get_all"), checked([this, scope, owner] {
        return db.get_all(scope, owner);
    })), resume);
}

auto settings_store::co_set(setting_scope scope, dpp::snowflake owner, std::string key, std::string value)
    -> result<void>
{
    return as_task(worker.run(op("set"), checked([this, scope, owner, key = std::move(key), value = std::move(value)] mutable {
        db.set(scope, owner, std::move(key), std::move(value));
    })), resume);
}

auto settings_store::co_erase(setting_scope scope, dpp::snowflake owner, std::string key)
    -> result<bool>
{
    return as_task(worker.run(op("erase"), checked([this, scope, owner, key = std::move(key)] {
        return db.erase(scope, owner, key);
    })), resume);
}

auto settings_store::co_change(setting_scope scope, dpp::snowflake owner, std::string key,
                               std::optional<std::string> value, setting_author by) -> result<std::optional<std::string>>
{
    return as_task(worker.run(op("change"), checked([this, scope, owner, key = std::move(key), value = std::move(value),
                                                 by = std::move(by)] mutable {
        return db.change(scope, owner, key, std::move(value), std::move(by), now_in_seconds());
    })), resume);
}

auto settings_store::co_expire_changes() -> result<int>
{
    return as_task(worker.run(op("expire_changes"), checked([this] {
        return db.erase_changes_before(now_in_seconds() - setting_change_retention);
    })), resume);
}

auto settings_store::co_attended(dpp::snowflake user_id) -> result<std::set<std::string>>
{
    return as_task(worker.run(op("attended"), checked([this, user_id] {
        return db.attended(user_id);
    })), resume);
}

auto settings_store::co_set_attended(dpp::snowflake user_id, std::set<std::string> present, std::vector<std::string> absent)
    -> result<attendance_changes>
{
    return as_task(worker.run(op("set_attended"), checked([this, user_id, present = std::move(present), absent = std::move(absent)] {
        return db.set_attended(user_id, present, absent);
    })), resume);
}

auto settings_store::co_stored_about(dpp::snowflake user_id, std::optional<std::uint64_t> dm_channel_id) -> result<user_data>
{
    return as_task(worker.run(op("stored_about"), checked([this, user_id, dm_channel_id] {
        return db.stored_about(user_id, dm_channel_id);
    })), resume);
}

auto settings_store::co_erase_user(dpp::snowflake user_id, std::optional<std::uint64_t> dm_channel_id) -> result<user_data>
{
    return as_task(worker.run(op("erase_user"), checked([this, user_id, dm_channel_id] {
        return db.erase_user(user_id, dm_channel_id, now_in_seconds());
    })), resume);
}

auto settings_store::co_expire_erasures() -> result<int>
{
    return as_task(worker.run(op("expire_erasures"), checked([this] {
        return db.erase_erasures_before(now_in_seconds() - erasure_retention);
    })), resume);
}

auto settings_store::co_set_pins(dpp::snowflake channel_id, std::set<std::uint64_t> pinned, std::vector<post> recent)
    -> result<pin_changes>
{
    return as_task(worker.run(op("set_pins"), checked([this, channel_id, pinned = std::move(pinned), recent = std::move(recent)] {
        return db.set_pins(channel_id, pinned, recent);
    })), resume);
}

auto settings_store::co_set_content_hash(dpp::snowflake message_id, std::uint64_t hash) -> result<bool>
{
    return as_task(worker.run(op("set_content_hash"), checked([this, message_id, hash] {
        return db.set_content_hash(message_id, hash);
    })), resume);
}

auto settings_store::co_erase_message(dpp::snowflake message_id) -> result<bool>
{
    return as_task(worker.run(op("erase_message"), checked([this, message_id] {
        return db.erase_message(message_id);
    })), resume);
}

auto settings_store::co_posts_in(dpp::snowflake channel_id) -> result<std::vector<post>>
{
    return as_task(worker.run(op("posts_in"), checked([this, channel_id] {
        return db.posts_in(channel_id);
    })), resume);
}

auto settings_store::co_pinned_posts() -> result<std::vector<post>>
{
    return as_task(worker.run(op("pinned_posts"), checked([this] {
        return db.pinned_posts();
    })), resume);
}

auto settings_store::co_count_settings() -> result<settings_counts>
{
    return as_task(worker.run(op("count_settings"), checked([this] {
        return db.count_settings();
    })), resume);
}

auto settings_store::co_quick_check() -> result<std::vector<std::string>>
{
    return as_task(worker.run(op("quick_check"), checked([this] {
        return db.quick_check();
    })), resume);
}

void settings_store::close()
{
    worker.close();
}

std::chrono::steady_clock::duration settings_store::oldest_operation_age() const
{
    return worker.oldest_operation_age();
}
