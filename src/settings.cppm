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
/* Settings of Discord users and servers, who changed them, the shows that users
 * attended, and the pinned posts, for commands to await. The database has a
 * thread of its own, so nothing here blocks except the constructor and close(). */
export module settings;

import std;
import dpp;
import async;
import db_worker;
import dpp_sender;
export import settings_db;

/* How long it is recorded who changed a setting. The privacy policy at
 * mikutime.link/bot/privacy/ promises this. */
export constexpr std::chrono::days setting_change_retention{30};

/* How long it is recorded that somebody erased their data, which the policy
 * promises too. Longer than the oldest backup is kept, or one could bring the
 * data back. */
export constexpr std::chrono::days erasure_retention{400};

/* What the store calls its operations when it tells the observer */
export constexpr auto store_operations = std::to_array<std::string_view>({
    "get", "get_all", "set", "erase", "change", "expire_changes", "attended", "set_attended",
    "stored_about", "erase_user", "expire_erasures", "set_pins", "set_content_hash",
    "erase_message", "posts_in", "pinned_posts", "count_settings", "quick_check",
});

export class settings_store
{
    template <class T>
    using result = dpp::task<std::expected<T, std::error_code>>;

    /* The worker is destroyed first, so no query is left when the database is */
    settings_db db;
    db_worker worker;
    resume_fn resume;

public:
    /* Coroutines continue through resume, which for the bot is
     * dpp::cluster::queue_work. Throws if the database can't be used. The
     * observer, if any, must outlive the store. */
    settings_store(const std::filesystem::path& path, resume_fn resume, db_observer* observer = nullptr);

    /* These throw dpp::task_cancelled_exception from co_await after close().
     * SQLite's errors have its own category; anything else that goes wrong is
     * songbot_error::database_failure. */
    result<std::optional<std::string>> co_get(setting_scope scope, dpp::snowflake owner, std::string key);
    result<std::map<std::string, std::string>> co_get_all(setting_scope scope, dpp::snowflake owner);
    result<void> co_set(setting_scope scope, dpp::snowflake owner, std::string key, std::string value);

    /* Whether there was one */
    result<bool> co_erase(setting_scope scope, dpp::snowflake owner, std::string key);

    /* As in settings_db */
    result<std::optional<std::string>> co_change(setting_scope scope, dpp::snowflake owner, std::string key,
                                                 std::optional<std::string> value, setting_author by);

    /* Forgets the changes older than setting_change_retention. Returns how many. */
    result<int> co_expire_changes();

    /* As in settings_db */
    result<std::set<std::string>> co_attended(dpp::snowflake user_id);
    result<attendance_changes> co_set_attended(dpp::snowflake user_id, std::set<std::string> present,
                                               std::vector<std::string> absent);
    result<user_data> co_stored_about(dpp::snowflake user_id, std::optional<std::uint64_t> dm_channel_id);
    result<user_data> co_erase_user(dpp::snowflake user_id, std::optional<std::uint64_t> dm_channel_id);

    /* Forgets the erasures older than erasure_retention. Returns how many. */
    result<int> co_expire_erasures();

    result<pin_changes> co_set_pins(dpp::snowflake channel_id, std::set<std::uint64_t> pinned, std::vector<post> recent);
    result<bool> co_set_content_hash(dpp::snowflake message_id, std::uint64_t hash);
    result<bool> co_erase_message(dpp::snowflake message_id);
    result<std::vector<post>> co_posts_in(dpp::snowflake channel_id);
    result<std::vector<post>> co_pinned_posts();

    /* For metrics, as in settings_db */
    result<settings_counts> co_count_settings();
    result<std::vector<std::string>> co_quick_check();

    /* Finishes what is queued and refuses the rest. Call it when the bot has
     * stopped, while the threads that resume runs on still exist. */
    void close();

    /* See db_worker */
    std::chrono::steady_clock::duration oldest_operation_age() const;
};
