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
/* The bot's config file and secrets */
export module config;

import std;

export struct bot_config
{
    std::string api_token;
    std::optional<std::string> public_key;
    std::optional<std::uint64_t> owner_id;
    /* The SQLite file. Without one, nothing is stored. */
    std::optional<std::filesystem::path> database;
};

/* From the file, and what it leaves out from the credentials directory, or for
 * the database from $SONGBOT_DATABASE */
export std::expected<bot_config, std::exception_ptr> get_config(std::string_view filename = "config.ini");
