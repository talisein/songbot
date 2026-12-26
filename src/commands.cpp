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
import std;

#include "commands.hpp"
#include "setlist_command.hpp"
#include "song_command.hpp"
#include "last_command.hpp"
#include "lastp_command.hpp"
#include "setlistlast_command.hpp"
#include "freq_command.hpp"
#include "freqtour_command.hpp"
#include "nextlive_command.hpp"
#include "lvchart_command.hpp"
#include "producer_command.hpp"

command_map
make_commands(context& ctx)
{
    command_map commands;
    commands.emplace("setlist", std::make_unique<setlist_command>(ctx));
    commands.emplace("song", std::make_unique<song_command>(ctx));
    commands.emplace("last", std::make_unique<last_command>(ctx));
    commands.emplace("lastp", std::make_unique<lastp_command>(ctx));
    commands.emplace("setlistlast", std::make_unique<setlistlast_command>(ctx));
    commands.emplace("freq", std::make_unique<freq_command>(ctx));
    commands.emplace("freqtour", std::make_unique<freqtour_command>(ctx));
    commands.emplace("nextlive", std::make_unique<nextlive_command>(ctx));
    commands.emplace("lvchart", std::make_unique<lvchart_command>(ctx));
    commands.emplace("producer", std::make_unique<producer_command>(ctx));
    return commands;
}
