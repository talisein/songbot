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
 * attended, and the pinned posts, in an SQLite file. Every call blocks, writes
 * until the disk has the data: commands use the module settings. Errors
 * are thrown, SQLite's as std::system_error. */
export module settings_db;

import std;
export import posts;

/* Stored in the database: don't renumber */
export enum class setting_scope : int
{
    user = 0,
    guild = 1,
};

/* Who changes a setting, and in which channel */
export struct setting_author
{
    std::uint64_t user_id;
    std::string username;
    std::uint64_t channel_id;
};

/* How many messages of the bot's */
export struct pin_changes
{
    int pinned = 0;
    int unpinned = 0;
};

/* How much is stored about a user, or was erased */
export struct user_data
{
    int shows = 0;
    int settings = 0;
    /* In the direct messages with the user */
    int posts = 0;
};

export struct attendance_changes
{
    int added = 0;
    int removed = 0;
};

/* How many settings are stored, and of how many users or servers */
export struct scope_counts
{
    int settings = 0;
    int owners = 0;
};

export struct settings_counts
{
    scope_counts user;
    scope_counts guild;
};

export class settings_db
{
public:
    /* Creates the file if there is none, and adds tables and columns that are
     * new. Throws if the tables in it are otherwise not what this version
     * expects, because sqlite_orm would drop them.
     *
     * If the file is a restored backup, this repeats the erasures that were
     * marked for it, see docs/settings-store.md. */
    explicit settings_db(const std::filesystem::path& path);
    ~settings_db();

    settings_db(settings_db&&) = delete;

    std::optional<std::string> get(setting_scope scope, std::uint64_t owner_id, const std::string& key);
    std::map<std::string, std::string> get_all(setting_scope scope, std::uint64_t owner_id);
    void set(setting_scope scope, std::uint64_t owner_id, std::string key, std::string value);

    /* Sets or, without a value, erases it, and returns what it was. If that is
     * something else, who changed it is recorded in the same transaction. */
    std::optional<std::string> change(setting_scope scope, std::uint64_t owner_id, const std::string& key,
                                      std::optional<std::string> value, setting_author by, std::chrono::sys_seconds now);

    /* Forgets who changed what before then. Returns how many changes. */
    int erase_changes_before(std::chrono::sys_seconds time);

    /* The show_key()s of the shows that the user attended. Some may be of no show
     * any more. */
    std::set<std::string> attended(std::uint64_t user_id);

    /* Adds some and removes others, and leaves the rest alone */
    attendance_changes set_attended(std::uint64_t user_id, const std::set<std::string>& present,
                                    const std::vector<std::string>& absent);

    /* What erase_user() would erase */
    user_data stored_about(std::uint64_t user_id, std::optional<std::uint64_t> dm_channel_id);

    /* Erases all that is stored about the user, except who changed a setting:
     * that stays for its 30 days, as the privacy policy says. THE ONLY PLACE
     * THAT DOES THIS: a new table with user IDs has to be added here.
     *
     * Posts are only known by their channel, so those pinned in the direct
     * messages with the user need its ID. That it happened is recorded, to do it
     * again if a backup is restored. */
    user_data erase_user(std::uint64_t user_id, std::optional<std::uint64_t> dm_channel_id, std::chrono::sys_seconds now);

    /* Forgets who erased their data before then. Returns how many times. */
    int erase_erasures_before(std::chrono::sys_seconds time);

    /* Whether there was one */
    bool erase(setting_scope scope, std::uint64_t owner_id, const std::string& key);

    /* Makes this what is pinned in the channel. The file gets those of the recent
     * posts that it doesn't have and that have a pinned message, with all their
     * messages. A post stays when it is unpinned, to be known if it is pinned
     * again. */
    pin_changes set_pins(std::uint64_t channel_id, const std::set<std::uint64_t>& pinned,
                         const std::vector<post>& recent);

    /* What the message says now. Whether it is stored. */
    bool set_content_hash(std::uint64_t message_id, std::uint64_t hash);

    /* For a deleted message. The post goes with its last one. */
    bool erase_message(std::uint64_t message_id);

    /* Pinned or not, with all their messages */
    std::vector<post> posts_in(std::uint64_t channel_id);

    /* Those with a pinned message, with all their messages */
    std::vector<post> pinned_posts();

    settings_counts count_settings();

    /* What SQLite finds wrong with the file: nothing, if it is intact. Reads all
     * of it. */
    std::vector<std::string> quick_check();

private:
    struct impl;
    std::unique_ptr<impl> p;
};
