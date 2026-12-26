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
}

settings_store::settings_store(const std::filesystem::path& path, resume_fn resume, db_observer* observer) :
    db(path), worker(observer), resume(std::move(resume))
{
}

auto settings_store::co_get(setting_scope scope, dpp::snowflake owner, std::string key)
    -> result<std::optional<std::string>>
{
    return as_task(worker.run("get", checked([this, scope, owner, key = std::move(key)] {
        return db.get(scope, owner, key);
    })), resume);
}

auto settings_store::co_get_all(setting_scope scope, dpp::snowflake owner)
    -> result<std::map<std::string, std::string>>
{
    return as_task(worker.run("get_all", checked([this, scope, owner] {
        return db.get_all(scope, owner);
    })), resume);
}

auto settings_store::co_set(setting_scope scope, dpp::snowflake owner, std::string key, std::string value)
    -> result<void>
{
    return as_task(worker.run("set", checked([this, scope, owner, key = std::move(key), value = std::move(value)] mutable {
        db.set(scope, owner, std::move(key), std::move(value));
    })), resume);
}

auto settings_store::co_erase(setting_scope scope, dpp::snowflake owner, std::string key)
    -> result<bool>
{
    return as_task(worker.run("erase", checked([this, scope, owner, key = std::move(key)] {
        return db.erase(scope, owner, key);
    })), resume);
}

auto settings_store::co_pin(dpp::snowflake message_id, std::optional<post> p) -> result<bool>
{
    return as_task(worker.run("pin", checked([this, message_id, p = std::move(p)] {
        return db.pin(message_id, p);
    })), resume);
}

auto settings_store::co_unpin(dpp::snowflake message_id) -> result<bool>
{
    return as_task(worker.run("unpin", checked([this, message_id] {
        return db.unpin(message_id);
    })), resume);
}

auto settings_store::co_erase_message(dpp::snowflake message_id) -> result<bool>
{
    return as_task(worker.run("erase_message", checked([this, message_id] {
        return db.erase_message(message_id);
    })), resume);
}

auto settings_store::co_pinned_posts() -> result<std::vector<post>>
{
    return as_task(worker.run("pinned_posts", checked([this] {
        return db.pinned_posts();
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

dpp::task<std::expected<pin_result, std::error_code>>
record_pin(settings_store& store, const recent_posts& recent, dpp::snowflake message_id, bool pinned)
{
    std::expected<bool, std::error_code> known;
    if (pinned) {
        known = co_await store.co_pin(message_id, recent.find(message_id));
    } else {
        known = co_await store.co_unpin(message_id);
    }
    if (!known) {
        co_return std::unexpected(known.error());
    }
    if (!*known) {
        co_return pin_result::unknown;
    }
    co_return pinned ? pin_result::recorded : pin_result::unpinned;
}
