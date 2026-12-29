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
/* What somebody heard at the shows they attended */
module concerts;

import std;
import magic_enum;
import songs;

namespace {
    /* An index in `songs` */
    using song_index = std::size_t;

    struct played_track
    {
        const SetlistTrack* track;
        song_index song;
    };

    /* The tracks with a virtual singer, by tour and in the order they were played */
    const std::map<ConcertTour, std::vector<played_track>>&
    sung_tracks()
    {
        /* Finding the songs is a linear search for each track */
        static const auto by_tour = [] {
            std::map<ConcertTour, std::vector<played_track>> tracks;
            for (const auto& track : setlists) {
                const auto song = find_song_for_track(track);
                if (!song || song->singer == NO_VIRTUAL_SINGER) {
                    continue;
                }
                const auto it = std::ranges::find_if(songs, [&song](const Song& other) {
                    return other.name == song->name && other.producer == song->producer;
                });
                tracks[track.concert_short_name].emplace_back(&track, static_cast<song_index>(it - songs.begin()));
            }
            for (auto& some : tracks | std::views::values) {
                std::ranges::stable_sort(some, {}, [](const auto& played) { return played.track->pos; });
            }
            return tracks;
        }();
        return by_tour;
    }

    struct started_show
    {
        live_event show;
        bool attended;
        /* Each once, in the order they were played */
        std::vector<song_index> songs;
    };

    /* Of all tours, in no particular order */
    std::vector<started_show>
    all_started_shows(const std::set<std::string>& attended, std::chrono::sys_seconds now)
    {
        const auto keys = merge_airings(attended);
        std::vector<started_show> shows;
        for (const auto tour : magic_enum::enum_values<ConcertTour>()) {
            const auto tracks = sung_tracks().find(tour);
            for (auto& show : get_started_shows(tour, now)) {
                std::vector<song_index> played;
                if (tracks != sung_tracks().end()) {
                    for (const auto& [track, song] : tracks->second) {
                        if (played_at(*track, show) && !std::ranges::contains(played, song)) {
                            played.push_back(song);
                        }
                    }
                }
                const bool was_there = keys.contains(show_key(show));
                shows.emplace_back(std::move(show), was_there, std::move(played));
            }
        }
        return shows;
    }
}

attendance_stats
get_attendance_stats(const std::set<std::string>& attended, std::chrono::sys_seconds now, bool include_spoilers)
{
    attendance_stats stats;
    std::set<ConcertTour> tours;
    std::set<std::string_view> cities;
    std::map<song_index, std::size_t> played, heard;
    for (const auto& [show, was_there, songs_played] : all_started_shows(attended, now)) {
        if (!include_spoilers && !is_past_spoiler_window(SetlistTrack{.concert_short_name = show.tour})) {
            stats.spoiler_shows += was_there;
            continue;
        }
        for (const auto song : songs_played) {
            ++played[song];
        }
        if (!was_there) {
            continue;
        }
        ++stats.shows;
        tours.insert(show.tour);
        if (!show.online && !show.city.empty()) {
            cities.insert(show.city);
        }
        for (const auto song : songs_played) {
            ++heard[song];
        }
    }
    stats.tours = tours.size();
    stats.cities = cities.size();
    stats.different_songs = heard.size();
    stats.songs_ever_played = played.size();

    for (const auto singer : {Miku, Rin, Len, Luka, MEIKO, KAITO, Teto, Gumi}) {
        std::size_t count = 0;
        for (const auto& [song, shows] : heard) {
            if (songs[song].singer & singer) {
                count += shows;
            }
        }
        if (count) {
            stats.singers.emplace_back(singer, count);
        }
    }
    std::ranges::stable_sort(stats.singers, std::greater{}, &std::pair<Singer, std::size_t>::second);

    for (const auto& [song, shows] : heard) {
        stats.songs_heard += shows;
    }
    return stats;
}

std::vector<song_plays>
get_missed_songs(const std::set<std::string>& attended, std::chrono::sys_seconds now, bool include_spoilers,
                 const std::set<ConcertSeries>& without)
{
    std::map<song_index, std::size_t> played;
    std::set<song_index> heard;
    for (const auto& [show, was_there, songs_played] : all_started_shows(attended, now)) {
        if (was_there) {
            heard.insert_range(songs_played);
        }
        const auto concert = lookup_concert(show.tour);
        if ((concert && without.contains(concert->series)) ||
            (!include_spoilers && !is_past_spoiler_window(SetlistTrack{.concert_short_name = show.tour}))) {
            continue;
        }
        for (const auto song : songs_played) {
            ++played[song];
        }
    }
    std::vector<song_plays> missed;
    for (const auto& [song, shows] : played) {
        if (!heard.contains(song)) {
            missed.emplace_back(songs[song], shows);
        }
    }
    std::ranges::stable_sort(missed, std::greater{}, &song_plays::shows);
    return missed;
}

std::vector<live_debut>
get_attended_debuts(const std::set<std::string>& attended, std::chrono::sys_seconds now)
{
    const auto starts = [](const started_show& show) { return show.show.start_time.get_sys_time(); };
    auto shows = all_started_shows(attended, now);
    std::ranges::stable_sort(shows, {}, starts);

    std::map<song_index, ConcertTour> debut_tours;
    std::set<song_index> heard;
    std::vector<std::vector<live_debut>> by_show;
    for (const auto& [show, was_there, songs_played] : shows) {
        std::vector<live_debut> debuts;
        for (const auto song : songs_played) {
            const auto debut_tour = debut_tours.try_emplace(song, show.tour).first->second;
            if (was_there && debut_tour == show.tour && heard.insert(song).second) {
                debuts.emplace_back(songs[song], show);
            }
        }
        by_show.push_back(std::move(debuts));
    }
    return by_show | std::views::reverse | std::views::join | std::ranges::to<std::vector>();
}

std::vector<live_event>
get_attended_plays(const Song& song, const std::set<std::string>& attended, std::chrono::sys_seconds now)
{
    const auto tracks = setlists
        | std::views::filter([&song](const auto& track) { return exact_song_track_match(song, track); })
        | std::ranges::to<std::vector>();
    const auto keys = merge_airings(attended);
    auto shows = get_shows_played(tracks, now);
    std::erase_if(shows, [&keys](const auto& show) { return !keys.contains(show_key(show)); });
    std::ranges::stable_sort(shows, std::greater{}, [](const auto& show) { return show.start_time.get_sys_time(); });
    return shows;
}
