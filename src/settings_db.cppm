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
/* Settings of Discord users and servers, and the pinned posts, in an SQLite file. Every call blocks,
 * writes until the disk has the data: commands use the module settings. Errors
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

export class settings_db
{
public:
    /* Creates the file if there is none, and adds tables and columns that are
     * new. Throws if the tables in it are otherwise not what this version
     * expects, because sqlite_orm would drop them. */
    explicit settings_db(const std::filesystem::path& path);
    ~settings_db();

    settings_db(settings_db&&) = delete;

    std::optional<std::string> get(setting_scope scope, std::uint64_t owner_id, const std::string& key);
    std::map<std::string, std::string> get_all(setting_scope scope, std::uint64_t owner_id);
    void set(setting_scope scope, std::uint64_t owner_id, std::string key, std::string value);

    /* Whether there was one */
    bool erase(setting_scope scope, std::uint64_t owner_id, const std::string& key);

    /* Marks the message as pinned. If the file doesn't have it yet, that takes
     * the post it is part of, which is stored with all its messages. Returns
     * whether the file has it now. */
    bool pin(std::uint64_t message_id, const std::optional<post>& p);

    /* The post stays, to be known if it is pinned again. Whether the file has
     * the message. */
    bool unpin(std::uint64_t message_id);

    /* For a deleted message. The post goes with its last one. */
    bool erase_message(std::uint64_t message_id);

    /* Those with a pinned message, with all their messages */
    std::vector<post> pinned_posts();

private:
    struct impl;
    std::unique_ptr<impl> p;
};
