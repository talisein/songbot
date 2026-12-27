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

/* Which show played what, and what to call a show. The shows are in
 * concerts-schedule.cpp. */
module concerts;

import std;
import magic_enum;

using namespace std::literals;

namespace {
    std::chrono::local_days
    local_date(const live_event& show)
    {
        return std::chrono::floor<std::chrono::days>(show.start_time.get_local_time());
    }

    std::string_view
    city_name(const live_event& show)
    {
        return show.known_as.empty() ? show.city : show.known_as;
    }

    /* From 1 */
    std::ptrdiff_t
    number_that_day(std::span<const live_event> shows, const live_event& show)
    {
        return 1 + std::ranges::count_if(shows, [&](const auto& other) {
            return local_date(other) == local_date(show) &&
                   other.start_time.get_sys_time() < show.start_time.get_sys_time();
        });
    }

    /* "Day 2", "Night 2", "Night", "Show 3", "Day 1 Show 3", or nothing if it was the only
     * show in the city. `local` are the shows in the city, in order. */
    std::string
    number_in_city(std::span<const live_event> local, const live_event& show)
    {
        if (local.size() < 2) {
            return {};
        }
        auto dates = local | std::views::transform(local_date) | std::ranges::to<std::vector>();
        const auto most_a_day = std::ranges::max(dates | std::views::transform([&](auto date) {
            return std::ranges::count(dates, date);
        }));
        const auto shows_that_day = std::ranges::count(dates, local_date(show));
        const auto [first, last] = std::ranges::unique(dates);
        dates.erase(first, last);

        const auto date_number = 1 + std::ranges::distance(dates.begin(), std::ranges::find(dates, local_date(show)));

        if (most_a_day > 2) {
            const auto number = number_that_day(local, show);
            if (dates.size() == 1) {
                return std::format("Show {}", number);
            }
            return shows_that_day == 1 ? std::format("Day {}", date_number)
                                       : std::format("Day {} Show {}", date_number, number);
        }

        bool night = false;
        if (most_a_day == 2) {
            night = shows_that_day == 2
                ? number_that_day(local, show) == 2
                : show.start_time.get_local_time() - local_date(show) >= 16h;
        }
        const auto part = night ? "Night"sv : "Day"sv;
        if (dates.size() == 1) {
            return std::string(part);
        }
        return std::format("{} {}", part, date_number);
    }
}

std::vector<live_event>
get_shows(ConcertTour tour)
{
    auto shows = get_live_events()
        | std::views::filter([tour](const auto& show) { return show.tour == tour; })
        | std::ranges::to<std::vector>();
    std::ranges::sort(shows, {}, [](const auto& show) { return show.start_time.get_sys_time(); });
    return shows;
}

bool
played_at(const SetlistTrack& track, const live_event& show)
{
    return track.concert_short_name == show.tour &&
           (!track.variant || std::ranges::contains(show.variants, *track.variant));
}

std::vector<SetlistTrack>
get_setlist(const live_event& show)
{
    return setlists
        | std::views::filter([&show](const auto& track) { return played_at(track, show); })
        | std::ranges::to<std::vector>();
}

std::string
show_label(const live_event& show)
{
    auto shows = get_shows(show.tour);
    std::erase_if(shows, [&show](const auto& other) { return city_name(other) != city_name(show); });

    /* There is no city to name if it was online. Lady Gaga's tour has none either. */
    auto where = show.online ? std::string{} : std::string(city_name(show));
    if (const auto number = number_in_city(shows, show); !number.empty()) {
        if (!where.empty()) {
            where += ' ';
        }
        where += number;
    }
    const auto title = tour_title(show.tour);
    return where.empty() ? std::string(title) : std::format("{}, {}", title, where);
}

std::string
show_key(const live_event& show)
{
    return std::format("{}/{:%F}/{}", magic_enum::enum_name(show.tour), local_date(show),
                       number_that_day(get_shows(show.tour), show));
}

std::optional<live_event>
lookup_show(std::string_view key)
{
    const auto tour = magic_enum::enum_cast<ConcertTour>(key.substr(0, key.find('/')));
    if (!tour) {
        return std::nullopt;
    }
    const auto shows = get_shows(*tour);
    const auto it = std::ranges::find(shows, key, show_key);
    if (it == shows.end()) {
        return std::nullopt;
    }
    return *it;
}

/* No default, so that the compiler warns about a new tour without one */
std::string_view
tour_title(ConcertTour tour)
{
    switch (tour) {
        case MIKUFES09:     return "Miku FES'09";
        case SANKYUGD:      return "39's Giving Day 2010";
        case MP2011Tokyo:
        case MP2011Sapporo:
        case MP2011SG:      return "MikuPa 2011";
        case Mikunopolis:   return "Mikunopolis";
        case MP2012Tokyo:
        case MP2012HKTW:    return "MikuPa 2012";
        case SANKYUGDF:     return "39's Giving Day 2012";
        case MP2013Sapporo:
        case MP2013Kansai:  return "MikuPa 2013";
        case MM2013:        return "Magical Mirai 2013";
        case GAGA:          return "Lady Gaga's artRAVE";
        case ME2014IN:      return "Miku Expo 2014 Indonesia";
        case MM2014:        return "Magical Mirai 2014";
        case ME2014LANY:    return "Miku Expo 2014 US";
        case SM2015:        return "Snow Miku 2015";
        case ME2015:        return "Miku Expo 2015";
        case MM2015:        return "Magical Mirai 2015";
        case ME2016JP:      return "Miku Expo 2016 Japan";
        case ME2016NA:      return "Miku Expo 2016 NA";
        case ME2016TW:      return "Miku Expo 2016 Taiwan";
        case MM2016:        return "Magical Mirai 2016";
        case ME2016CN:      return "Miku Expo 2016 China";
        case KODO2017:      return "Miku x Kodo 2017";
        case MM2017:        return "Magical Mirai 2017";
        case MWY2017:       return "Miku With You 2017";
        case ME2017MY:      return "Miku Expo 2017";
        case SM2018:        return "Snow Miku 2018";
        case KODO2018:      return "Miku x Kodo 2018";
        case ME2018NA:      return "Miku Expo 2018 NA";
        case MM2018:        return "Magical Mirai 2018";
        case MWY2018:       return "Miku With You 2018";
        case ME2018EU:      return "Miku Expo 2018 EU";
        case SM2019:        return "Snow Miku 2019";
        case ME2019TWHK:    return "Miku Expo 2019";
        case MM2019:        return "Magical Mirai 2019";
        case MWY2019:       return "Miku With You 2019";
        case ME2020EU:      return "Miku Expo 2020 EU";
        case ZERO:          return "Untitled 0";
        case MM2020:        return "Magical Mirai 2020";
        case MWY2020:       return "Miku With You 2020";
        case ME2021:        return "Miku Expo 2021 Online";
        case MM2021:        return "Magical Mirai 2021";
        case MWY2021:       return "Miku With You 2021";
        case MEREWIND:      return "Miku Expo Rewind";
        case MM2022:
        case MM10Sapporo:   return "Magical Mirai 10th Anniversary";
        case MEREWINDPLUS:  return "Miku Expo Rewind+";
        case Thunderbolt:   return "Japan Tour 2023 Thunderbolt";
        case KODO2023:      return "Miku x Kodo 2023";
        case MM2023:        return "Magical Mirai 2023";
        case ME2023VR:      return "Miku Expo 2023 VR";
        case MIKUFES24:     return "Miku FES'24";
        case ME2024NA:      return "Miku Expo 2024 NA";
        case Coachella24:   return "Coachella 2024";
        case MWY2024:       return "Miku With You 2024";
        case MM2024:        return "Magical Mirai 2024";
        case ME2024EU:      return "Miku Expo 2024 EU";
        case ME2024NZAU:    return "Miku Expo 2024 NZ & AU";
        case Blooming:      return "Japan Tour 2025 Blooming";
        case MM2025:        return "Magical Mirai 2025";
        case KAGA14:        return "Rin & Len 14th Birthday Party";
        case MK15:          return "MEIKO & KAITO 15th Anniversary";
        case ME2025:        return "Miku Expo 2025";
        case GALAXY2020:    return "Galaxy Live 2020";
        case GALAXY2021:    return "Galaxy Live 2021";
        case MWY2025:       return "Miku With You 2025";
        case LAWSON:        return "Lawson 50th Anniversary Live";
        case DECO:          return "DecoMiku Live";
        case VOLTAGE:       return "Project Voltage Live";
        case ME2026NA:      return "Miku Expo 2026 NA";
        case MM2026:        return "Magical Mirai 2026";
        case MWY2026:       return "Miku With You 2026";
        case ME2026EU:      return "Miku Expo 2026 EU";
        case SM2027:        return "Snow Miku 2027";
    }
    return magic_enum::enum_name(tour);
}
