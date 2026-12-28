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
/* When a song was played */
module commands:history;

import std;
import bot;
import dpp;
import prometheus;
import songs;

struct concert_history
{
    std::string main_text;
    std::string priors_text;
};

/* The user of a command, and the shows they recorded with /attended */
struct attendance
{
    std::string mention;
    /* From show_key(), of first airings only */
    std::set<std::string> shows;
};

/* Of who used the command. Nothing if they recorded no shows, or it can't be read. */
dpp::task<std::optional<attendance>> co_attendance(const dpp::interaction_create_t& event, context* ctx);

/* The same shows, for a command that is about nothing else. If there are none, or they
 * can't be read, it tells the user so and returns nullopt. */
dpp::task<std::expected<std::optional<std::set<std::string>>, std::error_code>>
co_attended_or_reply(const dpp::slashcommand_t& event, context* ctx, std::string_view command,
                     prometheus::Counter* success_counter, prometheus::Counter* failure_counter);

/* Without spoilers, it leaves out tours that are still running. With somebody's
 * attendance, it says at how many shows they heard the song, and has those tours in bold. */
concert_history build_concert_history(const Song& song, bool include_spoilers, const std::optional<attendance>& attended);
