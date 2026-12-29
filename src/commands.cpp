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
module commands;

import std;
import :factories;
import bot;

command_map
make_commands(context& ctx)
{
    command_map commands;
    commands.emplace("setlist", make_setlist_command(ctx));
    commands.emplace("song", make_song_command(ctx));
    commands.emplace("last", make_last_command(ctx));
    commands.emplace("lastp", make_lastp_command(ctx));
    commands.emplace("setlistlast", make_setlistlast_command(ctx));
    commands.emplace("setlistmodules", make_setlistmodules_command(ctx));
    commands.emplace("freq", make_freq_command(ctx));
    commands.emplace("freqtour", make_freqtour_command(ctx));
    commands.emplace("nextlive", make_nextlive_command(ctx));
    commands.emplace("lvchart", make_lvchart_command(ctx));
    commands.emplace("module", make_module_command(ctx));
    commands.emplace("producer", make_producer_command(ctx));
    commands.emplace("config", make_config_command(ctx));
    commands.emplace("attended", make_attended_command(ctx));
    commands.emplace("mystats", make_mystats_command(ctx));
    commands.emplace("mydebuts", make_mydebuts_command(ctx));
    commands.emplace("mymisses", make_mymisses_command(ctx));
    commands.emplace("mylast", make_mylast_command(ctx));
    commands.emplace("erase-my-data", make_erase_command(ctx));
    return commands;
}
