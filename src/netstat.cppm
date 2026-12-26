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

/* The network namespace's protocol counters, as /proc/net/snmp and
 * /proc/net/netstat show them to this process. Inside the container that is
 * the container's own namespace: the bot's side of pasta, which the host's
 * node-exporter cannot see. */
export module netstat;

import std;

export namespace netstat {
    struct counter
    {
        std::string group;
        std::string field;
        std::int64_t value;
    };

    /* Both files are pairs of lines, "Group: name name ..." then
     * "Group: value value ...". A pair whose counts disagree is skipped. */
    std::vector<counter> parse(std::string_view text);

    /* Tcp, TcpExt and IpExt from both files; empty if neither can be read */
    std::vector<counter> read_tcp_counters();
}
