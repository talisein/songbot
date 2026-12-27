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
import :history;
import songs;
import markup;
import concerts;
import games;

concert_history build_concert_history(const Song& song, bool include_spoilers)
{
    using namespace std::literals;
    concert_history result;

    auto prev_concerts_rng = std::views::filter(std::views::reverse(setlists), std::bind_front<exact_song_track_match>(song)) |
        std::views::filter([include_spoilers](const SetlistTrack& track) {
            return include_spoilers || is_past_spoiler_window(track);
        });
    std::ostringstream ss;
    std::ostringstream priors;

    if (std::ranges::empty(prev_concerts_rng)) {
        if (song_is_game_track(song)) {
            ss << std::format("{} hasn't been performed at a concert yet, but it is in the Project DIVA games.", song);
        } else {
            ss << std::format("{} isn't in a concert or game I know about yet — I just think it's neat!", song);
        }
    } else {
        auto count = std::ranges::distance(prev_concerts_rng);
        ss << std::format("{} last played at {}", song, lookup_concert(std::ranges::begin(prev_concerts_rng)->concert_short_name)->name);
        ss << std::ranges::begin(prev_concerts_rng)->variant.transform([](const auto &v) { return std::format(" `{}`. ", v); }).value_or(".");

        auto remaining_concerts_rng = std::views::drop(prev_concerts_rng, 1);
        if (std::ranges::empty(remaining_concerts_rng)) {
            ss << " That's the only time its played!";
        } else {
            priors << "Prior lives: ";
            priors << tour_to_string(std::ranges::begin(remaining_concerts_rng)->concert_short_name);
            if (auto it = std::ranges::begin(remaining_concerts_rng); it->variant.has_value()) {
                priors << " `" << it->variant.value() << "`";
            }

            for (auto track : std::views::drop(remaining_concerts_rng, 1)) {
                priors << ", " << tour_to_string(track.concert_short_name);
                if (track.variant.has_value()) {
                    priors << " `" << track.variant.value() << "`";
                }
            }
            priors << ". " << count << " times total.";
            priors << " Frequency Rank " << get_song_frequency_rank(song.name);
        }
    }

    result.main_text = ss.str();
    result.priors_text = priors.str();
    return result;
}
