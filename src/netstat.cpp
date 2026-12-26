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

module netstat;

import std;

namespace {
    std::vector<std::string_view>
    split_words(std::string_view line)
    {
        std::vector<std::string_view> words;
        for (auto w : line | std::views::split(' ')) {
            if (!w.empty()) {
                words.emplace_back(w.begin(), w.end());
            }
        }
        return words;
    }

    std::string
    slurp(const char* path)
    {
        std::ifstream in(path);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
}

std::vector<netstat::counter>
netstat::parse(std::string_view text)
{
    std::vector<counter> out;
    std::vector<std::string_view> lines;
    for (auto l : text | std::views::split('\n')) {
        if (!l.empty()) {
            lines.emplace_back(l.begin(), l.end());
        }
    }
    std::size_t i = 0;
    while (i + 1 < lines.size()) {
        const auto names = split_words(lines[i]);
        const auto values = split_words(lines[i + 1]);
        if (names.empty() || names.size() != values.size() || names[0] != values[0] || !names[0].ends_with(':')) {
            /* Out of step; resync on the next line */
            ++i;
            continue;
        }
        i += 2;
        const std::string group{names[0].substr(0, names[0].size() - 1)};
        for (std::size_t j = 1; j < names.size(); ++j) {
            std::int64_t v = 0;
            const auto s = values[j];
            if (std::from_chars(s.data(), s.data() + s.size(), v).ec == std::errc{}) {
                out.push_back({group, std::string{names[j]}, v});
            }
        }
    }
    return out;
}

std::vector<netstat::counter>
netstat::read_tcp_counters()
{
    std::vector<counter> out;
    for (const char* path : {"/proc/net/snmp", "/proc/net/netstat"}) {
        for (auto& c : parse(slurp(path))) {
            if (c.group == "Tcp" || c.group == "TcpExt" || c.group == "IpExt") {
                out.push_back(std::move(c));
            }
        }
    }
    return out;
}
