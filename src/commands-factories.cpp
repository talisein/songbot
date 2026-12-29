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
/* One for each command. The classes are private to their files. */
module commands:factories;

import std;
import bot;

std::unique_ptr<iface_command> make_setlist_command(context& ctx);
std::unique_ptr<iface_command> make_song_command(context& ctx);
std::unique_ptr<iface_command> make_last_command(context& ctx);
std::unique_ptr<iface_command> make_lastp_command(context& ctx);
std::unique_ptr<iface_command> make_setlistlast_command(context& ctx);
std::unique_ptr<iface_command> make_setlistmodules_command(context& ctx);
std::unique_ptr<iface_command> make_freq_command(context& ctx);
std::unique_ptr<iface_command> make_freqtour_command(context& ctx);
std::unique_ptr<iface_command> make_nextlive_command(context& ctx);
std::unique_ptr<iface_command> make_lvchart_command(context& ctx);
std::unique_ptr<iface_command> make_module_command(context& ctx);
std::unique_ptr<iface_command> make_producer_command(context& ctx);
std::unique_ptr<iface_command> make_config_command(context& ctx);
std::unique_ptr<iface_command> make_attended_command(context& ctx);
std::unique_ptr<iface_command> make_mystats_command(context& ctx);
std::unique_ptr<iface_command> make_mydebuts_command(context& ctx);
std::unique_ptr<iface_command> make_mymisses_command(context& ctx);
std::unique_ptr<iface_command> make_mylast_command(context& ctx);
std::unique_ptr<iface_command> make_erase_command(context& ctx);
