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
import boost.ut;
import guild_settings;

int main()
{
    using namespace boost::ut;
    using namespace std::literals;

    "Channels are written in order and read again"_test = [] {
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        const channel_set channels{max, 39, 1493845020401471508};
        const auto text = format_channels(channels);
        expect(text == "39,1493845020401471508,18446744073709551615"s);
        const bool same = parse_channels(text) == channels;
        expect(same);
    };

    "No channels are an empty string"_test = [] {
        expect(format_channels({}).empty());
        expect(parse_channels("").empty());
    };

    "What isn't an ID is left out"_test = [] {
        const auto kept = [](std::string_view text) { return format_channels(parse_channels(text)); };
        expect(kept("39,,miku,-1,40x, 41,0,42,") == "39,42"s);
        expect(kept("18446744073709551616,39") == "39"s);
        expect(kept("39,39") == "39"s);
    };
}
