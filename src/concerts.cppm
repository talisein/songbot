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

/* Concerts, their setlists and show times, and how often songs were played */
export module concerts;

import std;
import costumes;
import songs;

export enum ConcertSeries
{
    MIKUFES,
    MIKUSGIVINGS_DAY,
    MIKUNOPOLIS,
    MIKU_EXPO, // 82
    MAGICAL_MIRAI, // 81
    SNOW_MIKU, // 204
    MIKUPA, // EventSeries 219
    MIKU_WITH_YOU, // 173
    JAPAN_TOUR,
    KODO, // 255
    ANNIVERSARY,
    NICONICO,
    GALAXY,
    NO_SERIES,
};

export enum ConcertTour
{
    MIKUFES09,
    SANKYUGD,
    MP2011Tokyo,
    Mikunopolis,
    MP2011Sapporo,
    MP2011SG,
    MP2012Tokyo,
    SANKYUGDF,
    MP2012HKTW,
    MP2013Sapporo,
    MP2013Kansai,
    MM2013,
    GAGA,
    ME2014IN,
    MM2014,
    ME2014LANY,
    SM2015,
    ME2015,
    MM2015,
    ME2016JP,
    ME2016NA,
    ME2016TW,
    MM2016,
    ME2016CN,
    KODO2017,
    MM2017,
    MWY2017,
    ME2017MY,
    SM2018,
    KODO2018,
    ME2018NA,
    MM2018,
    MWY2018,
    ME2018EU,
    SM2019,
    ME2019TWHK,
    MM2019,
    MWY2019,
    ME2020EU,
    ZERO,
    MM2020,
    MWY2020,
    ME2021,
    MM2021,
    MWY2021,
    MEREWIND,
    MM2022,
    MEREWINDPLUS,
    MM10Sapporo,
    Thunderbolt,
    KODO2023,
    MM2023,
    ME2023VR,
    MIKUFES24,
    ME2024NA,
    Coachella24,
    MWY2024,
    MM2024,
    ME2024EU,
    ME2024NZAU,
    Blooming,
    MM2025,
    KAGA14,
    MK15,
    ME2025,
    GALAXY2020,
    GALAXY2021,
    MWY2025,
    LAWSON,
    DECO,
    VOLTAGE,
    ME2026NA,
    MM2026,
    MWY2026,
    ME2026EU,
    SM2027
};

export struct Concert
{
    ConcertSeries series;
    std::string_view name;
    ConcertTour short_name;
    std::chrono::year_month_day date; // first day in series
    std::optional<std::chrono::year_month_day> last_date;
    std::optional<std::uint64_t> vocadb_event_id; // "ReleaseEvent"
};

/* A time zone that remembers the IANA name it was looked up by.
   locate_zone() follows tzdb links, so Europe/Amsterdam would
   otherwise report itself as Europe/Brussels. */
export struct named_zone
{
    std::chrono::time_zone const * zone;
    std::string_view name;
    std::chrono::time_zone const * operator->() const { return zone; }
};

export struct live_event
{
    ConcertTour tour;
    std::uint64_t vocadb_id;
    std::chrono::zoned_time<std::chrono::seconds, named_zone> start_time;
    std::string_view location_name;
    std::string_view city;
    std::string_view location_link;
    /* nullopt means default_show_duration */
    std::optional<std::chrono::minutes> duration;
    /* Which of the setlist's variants this show played, each spelled exactly
       as in SetlistTrack::variant */
    std::vector<std::string_view> variants;
    /* What people call the city, if not `city`: Magical Mirai's "Tokyo" is in Chiba.
       Or what they say instead of a city: Coachella's "Week 1" */
    std::string_view known_as;
    bool online = false;
    /* If false, only the date is known and the time is made up */
    bool time_known = true;
};

export constexpr std::chrono::minutes default_show_duration = std::chrono::hours{2};

export struct SetlistTrack
{
    ConcertTour concert_short_name;
    int pos;
    std::string_view song;
    std::optional<std::string_view> producer;
    /* E.g. "Set A", "Osaka", "Day 2&3". Played only at the shows that list it
       in live_event::variants; without one, played at every show. */
    std::optional<std::string_view> variant;
    std::optional<std::string_view> remix; // E.g. -Reloaded-
    std::optional<std::uint64_t> remix_id; // vocadb id for reloaded
    std::optional<std::string_view> emoji_override; // Darkness
    /* What the singers wore. A singer without one here wore the default
       costume, or we don't know. From docs/costumes.tsv. */
    std::span<const Costume> costumes = {};

    /* For the table: SetlistTrack{ ... }.wearing({MIKU_CUTE, RIN_CUTE}) */
    [[nodiscard]] consteval SetlistTrack
    wearing(std::initializer_list<Costume> worn) const
    {
        auto track = *this;
        /* The list is a temporary, so a span of it would dangle */
        track.costumes = std::define_static_array(worn);
        return track;
    }
};

export struct song_frequency
{
    std::string_view song_name;
    std::optional<std::string_view> producer;
    std::size_t count;
};

/* In chronological order. The tables are in concerts-setlists.cpp. */
export extern const std::span<const Concert> concerts;
export extern const std::span<const SetlistTrack> setlists;

export [[nodiscard]] std::string_view tour_to_string(ConcertTour tour);
export [[nodiscard]] std::optional<ConcertTour> tour_from_string(std::string_view tour);

export [[nodiscard]] std::optional<Concert> lookup_concert(ConcertTour tour);
export [[nodiscard]] std::optional<Concert> lookup_concert(std::string_view tour);
/* Substring search in tour and concert names */
export [[nodiscard]] std::vector<Concert> match_concerts(std::string_view needle);

export [[nodiscard]] std::vector<SetlistTrack> get_setlist(ConcertTour tour);
export [[nodiscard]] std::vector<SetlistTrack> get_setlist(std::string_view tour);
export std::span<const SetlistTrack> get_setlists();
export std::span<const Concert> get_concerts();

export constexpr auto exact_song_track_match = [](const Song& song, const SetlistTrack& track) constexpr {
  return song.name == track.song && song.producer == track.producer.value_or(song.producer);
};

export std::expected<Song, std::error_code> find_song_for_track(const SetlistTrack& track);
export bool song_is_concert_track(const Song& song);

/* Most frequent first */
export extern const std::span<const song_frequency> song_frequencies;
export extern const std::span<const song_frequency> song_frequencies_expo;
export extern const std::span<const song_frequency> song_frequencies_mirai;
export extern const std::span<const song_frequency> song_frequencies_mwy;
export extern const std::span<const song_frequency> song_frequencies_mikupa;
export extern const std::span<const song_frequency> song_frequencies_snowmiku;

/* From 1. A song that was never played ranks last. */
export std::size_t get_song_frequency_rank(std::string_view song_name);

/* Every show with a known start time, in concerts-schedule.cpp */
export [[nodiscard]] const std::vector<live_event>& get_live_events();
export [[nodiscard]] std::optional<std::chrono::sys_seconds> latest_show_start(ConcertTour tour);
/* The earliest show strictly after `now`, optionally restricted to one tour */
export [[nodiscard]]
std::optional<live_event> next_live_event(std::chrono::sys_seconds now, std::optional<ConcertTour> tour = std::nullopt);
export [[nodiscard]] bool is_past_spoiler_window(const SetlistTrack& track);

/* The shows of a tour, in chronological order */
export [[nodiscard]] std::vector<live_event> get_shows(ConcertTour tour);
export [[nodiscard]] bool played_at(const SetlistTrack& track, const live_event& show);
/* In the order of the table, which isn't always that of the positions */
export [[nodiscard]] std::vector<SetlistTrack> get_setlist(const live_event& show);

/* For people, e.g. "Miku Expo" */
export [[nodiscard]] std::string_view series_title(ConcertSeries series);
/* For people, e.g. "Miku Expo 2025" */
export [[nodiscard]] std::string_view tour_title(ConcertTour tour);
/* The same, with the cities if other tours have the same title: "MikuPa 2011, Tokyo" */
export [[nodiscard]] std::string tour_label(ConcertTour tour);
/* For people who know which tour it is, e.g. "Seoul Day 2". The title of the tour if
 * there is nothing else to say. All airings of an online show have the same name. */
export [[nodiscard]] std::string show_name(const live_event& show);
/* For people, e.g. "Miku Expo 2025, Seoul Day 2" or "Magical Mirai 2025, Osaka Night 3" */
export [[nodiscard]] std::string show_label(const live_event& show);

/* An online show is often aired several times, for other time zones or on a second
 * day. These are all the airings of the same setlist, in chronological order. Of a
 * show with an audience, only the show itself. */
export [[nodiscard]] std::vector<live_event> get_airings(const live_event& show);
/* The shows of a tour that have started by now, in chronological order. Only the
 * first airing of an online show. */
export [[nodiscard]] std::vector<live_event> get_started_shows(ConcertTour tour, std::chrono::sys_seconds now);
/* Those of these shows that played any of the tracks, in the order that the tours
 * have in `tracks`. Each show is there once, whatever number of tracks it played. */
export [[nodiscard]] std::vector<live_event> get_shows_played(std::span<const SetlistTrack> tracks, std::chrono::sys_seconds now);
/* The tours with such a show that have every word of the text, or one that starts
 * with it, in their names, years, cities or venues. The best match first, then the
 * latest tour. All of them if there is no text. */
export [[nodiscard]] std::vector<ConcertTour> match_tours(std::string_view text, std::chrono::sys_seconds now);

/* For storage, e.g. "ME2025/2025-11-30/1": the tour's enumerator, the local
 * date, and the number of the show on that day. THESE GET STORED, SO THEY MUST
 * NOT CHANGE: don't rename an enumerator, correct a date, or add an earlier
 * show to a day without converting what is stored. Times, venues, cities and
 * labels aren't part of it. */
export [[nodiscard]] std::string show_key(const live_event& show);
export [[nodiscard]] std::optional<live_event> lookup_show(std::string_view key);
/* An online show counts once, as its first airing. Others may be stored from when
 * each was a show of its own. Keeps the keys that no show has. */
export [[nodiscard]] std::set<std::string> merge_airings(const std::set<std::string>& keys);

/* What somebody heard at the shows they attended. A song counts once for each show
 * that played it, and only if it has a virtual singer. */
export struct attendance_stats
{
    std::size_t shows = 0;
    std::size_t tours = 0;
    /* Of the shows with an audience */
    std::size_t cities = 0;
    std::size_t songs_heard = 0;
    std::size_t different_songs = 0;
    /* Different songs at all shows that have started, attended or not */
    std::size_t songs_ever_played = 0;
    /* A duet counts for each singer. Whoever was heard most is first, and who
     * wasn't heard is left out. */
    std::vector<std::pair<Singer, std::size_t>> singers;
    /* Attended, but left out of all of the above as spoilers */
    std::size_t spoiler_shows = 0;
};

/* From keys of show_key(). Those that no show has are ignored. Without spoilers, it
 * leaves out tours that are still running. */
export [[nodiscard]] attendance_stats
get_attendance_stats(const std::set<std::string>& attended, std::chrono::sys_seconds now, bool include_spoilers);

export struct song_plays
{
    Song song;
    std::size_t shows;
};

/* The songs heard at none of these shows, those played at the most shows first. Only
 * songs with a virtual singer. Shows of the series in `without` don't count as playing a
 * song, but a song heard there was heard. Without spoilers, the same goes for tours
 * that are still running. */
export [[nodiscard]] std::vector<song_plays>
get_missed_songs(const std::set<std::string>& attended, std::chrono::sys_seconds now, bool include_spoilers,
                 const std::set<ConcertSeries>& without = {});

export struct live_debut
{
    Song song;
    /* The first of the attended shows on that tour that played it */
    live_event show;
};

/* The songs heard at these shows on the tour that first played them, at its first show
 * or a later one. The latest show first, and within a show in the order it played them.
 * Only songs with a virtual singer. */
export [[nodiscard]] std::vector<live_debut>
get_attended_debuts(const std::set<std::string>& attended, std::chrono::sys_seconds now);

/* Those of the attended shows that played the song, the latest first. An online show is
 * there once, as its first airing. */
export [[nodiscard]] std::vector<live_event>
get_attended_plays(const Song& song, const std::set<std::string>& attended, std::chrono::sys_seconds now);

/* The day this interface was compiled, which in the container can be earlier
 * than the day the concert data was. */
export consteval std::chrono::year_month_day
get_build_date()
{
    namespace ch = std::chrono;
    constexpr std::string_view date_str = __DATE__;

    constexpr auto day_lambda = [](auto date_str) constexpr -> ch::day {
        auto day_start_idx = 4;
        if (date_str[day_start_idx] == ' ')
            day_start_idx = 5;
        auto day_str = date_str.substr(day_start_idx, 2);
        unsigned int day;
        auto res = std::from_chars(day_str.begin(), day_str.end(), day);
        return ch::day{day};
    };
    constexpr ch::day day_value {day_lambda(date_str)};

    constexpr auto month_lambda = [](auto month_name) constexpr -> ch::month {
        struct {
            std::string_view name;
            ch::month month_enum;
        } constexpr month_table_def[] = {
            {"Jan", ch::January}, {"Feb", ch::February}, {"Mar", ch::March},
            {"Apr", ch::April}, {"May", ch::May}, {"Jun", ch::June},
            {"Jul", ch::July}, {"Aug", ch::August}, {"Sep", ch::September},
            {"Oct", ch::October}, {"Nov", ch::November}, {"Dec", ch::December}
        };
        constexpr std::array month_table = std::to_array(month_table_def);

        for (const auto mapping : month_table) {
            if (mapping.name == month_name) {
                return mapping.month_enum;
            }
        }
    };
    constexpr ch::month month_value = month_lambda(date_str.substr(0, 3));

    constexpr auto year_str = date_str.substr(date_str.rfind(' ') + 1);
    constexpr auto year_lambda = [](auto year_str) constexpr -> ch::year {
        unsigned int year;
        auto res = std::from_chars(year_str.begin(), year_str.end(), year);
        return ch::year(year);
    };
    constexpr ch::year year_value{year_lambda(year_str)};

    return year_value / month_value / day_value;
}

/* WHO WORE WHAT. Without spoilers, tours whose setlist is still one don't count. */

/* The song that somebody wore a costume for */
export struct costume_use
{
    Song song;
    /* The latest first */
    std::vector<ConcertTour> tours;
    /* What else was worn for it on these tours: by the others in a duet, or by
     * the same singer, if they changed */
    std::vector<Costume> others;
};

/* The song played last is first */
export [[nodiscard]] std::vector<costume_use> get_costume_uses(Costume costume, bool include_spoilers);

/* Whether a costume was only worn on tours whose setlist is still a spoiler */
export [[nodiscard]] bool costume_is_spoiler(Costume costume);

export struct costume_match
{
    Costume costume;
    /* If it was found by the song it was worn for and not by its own name */
    std::optional<Song> song;
};

/* Substring search in the names of costumes, and then as match_songs_indexed()
 * does it in those of the songs. Each costume is there once. Without a needle
 * it is all of them, the most worn first. */
export [[nodiscard]] std::vector<costume_match> match_costumes(std::string_view needle, bool include_spoilers);

/* What somebody means who typed all of this: if it is the full name of a costume
 * or a song, nothing that only contains it */
export [[nodiscard]] std::vector<costume_match> find_costumes(std::string_view name, bool include_spoilers);

/* For people, e.g. "Vegetable Juice → Natural (Miku)" if it was found by the song,
 * or "Natural (Miku) · 5 songs". At most 100 bytes, as Discord wants it. */
export [[nodiscard]] std::string costume_match_label(const costume_match& match, bool include_spoilers);
