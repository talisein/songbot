import std;
import boost.ut;
import songs;
import concerts;
import costumes;
import songbot.errors;
import tables;
import magic_enum;

/* THE COSTUMES. Outside main(), because Boost.UT's operators there get in the way of
 * comparing and combining anything else. */
namespace {
using namespace std::literals;

void
check(bool passed, std::string_view what = {}, std::source_location where = std::source_location::current())
{
    boost::ut::expect(passed) << "line" << where.line() << what;
}

void
find_costumes_by_names()
{
    const auto labels = [](const std::vector<costume_match>& matches) {
        return matches | std::views::transform([](const auto& match) { return costume_match_label(match, true); })
            | std::ranges::to<std::vector>();
    };
    const auto found = [](const std::vector<costume_match>& matches) {
        return matches | std::views::transform(&costume_match::costume) | std::ranges::to<std::set>();
    };
    using enum Costume;

    /* By another name of the song, whatever its case */
    const std::set popipo{MIKU_HEART_HUNTER, MIKU_NATURAL, MIKU_JERSEY, MIKU_AMERICANA};
    for (const auto name : {"popipo"sv, "PoPiPo"sv, "vegetable juice"sv}) {
        std::set<Costume> by_song;
        for (const auto& match : match_costumes(name, true)) {
            if (match.song && match.song->name == "Vegetable Juice") {
                by_song.insert(match.costume);
            }
        }
        check(by_song == popipo, name);
        check(found(find_costumes(name, true)) == popipo, name);
    }
    check(std::ranges::contains(labels(match_costumes("popipo", true)), "Vegetable Juice → Natural (Miku)"s));

    /* Its own name goes first, in any language */
    check(match_costumes("natural", true).front().costume == MIKU_NATURAL);
    check(!match_costumes("natural", true).front().song.has_value());
    check(found(find_costumes("セレブレーション", true)) == std::set{MIKU_CELEBRATION});
    check(found(find_costumes("cute", true)) == std::set{MIKU_CUTE, RIN_CUTE});

    /* One that has the name of its song is there once, as itself */
    check(std::ranges::count(match_costumes("highlight", true), MIKU_HIGHLIGHT, &costume_match::costume) == 1);
    check(labels(find_costumes("highlight", true)).at(0) == "Highlight (Miku) · Highlight");

    check(std::ranges::contains(labels(match_costumes("lucky orb", true)), "Lucky☆Orb (Miku) · Lucky☆Orb"s));

    /* Not what was worn for "Meltdown" */
    check(!found(find_costumes("Melt", true)).contains(RIN_REACTOR));
    check(found(find_costumes("Meltdown", true)).contains(RIN_REACTOR));
    check(find_costumes("", true).empty());
    check(find_costumes("there is no such thing", true).empty());

    /* Without a needle, all of them */
    const auto all = match_costumes("", true);
    check(all.size() == costumes.size());
    const auto worn = [](const costume_match& match) {
        return std::ranges::count_if(get_setlists(), [&match](const auto& track) {
            return std::ranges::contains(track.costumes, match.costume); });
    };
    check(std::ranges::is_sorted(all, std::greater{}, worn));
}

void
describe_costumes()
{
    using enum Costume;
    std::size_t worn = 0;
    for (const auto& info : costumes) {
        const auto name = magic_enum::enum_name(info.id);
        check(magic_enum::enum_cast<Costume>(name) == info.id, info.name);
        check(costume_match_label({info.id, std::nullopt}, true).size() <= 100, name);
        check(costume_is_spoiler(info.id) == (get_costume_uses(info.id, false).empty() && !get_costume_uses(info.id, true).empty()));
        for (const auto& use : get_costume_uses(info.id, true)) {
            check(costume_match_label({info.id, use.song}, true).size() <= 100, name);
            check(!use.tours.empty() && !std::ranges::contains(use.others, info.id), name);
            check(std::ranges::is_sorted(use.tours, std::greater{}, [](ConcertTour tour) {
                return std::ranges::find(get_concerts(), tour, &Concert::short_name) - get_concerts().begin(); }), name);
            for (const auto tour : use.tours) {
                worn += std::ranges::any_of(get_setlist(tour), [&](const auto& track) {
                    return track.song == use.song.name && std::ranges::contains(track.costumes, info.id); });
            }
        }
    }
    /* Each costume, song and tour in the setlists once */
    std::set<std::tuple<Costume, std::string_view, std::string_view, ConcertTour>> expected;
    for (const auto& track : get_setlists()) {
        for (const auto costume : track.costumes) {
            expected.emplace(costume, track.song, track.producer.value_or(""sv), track.concert_short_name);
        }
    }
    check(worn == expected.size());

    /* A duet: each names the other */
    const auto gretel = get_costume_uses(RIN_PATISSIER_GRETEL, true);
    check(std::ranges::any_of(gretel, [](const auto& use) { return std::ranges::contains(use.others, LEN_PATISSIER_HANSEL); }));
}

void
hide_spoiler_costumes()
{
    /* Whatever is one now: nothing of it may be found without spoilers */
    for (const auto& track : get_setlists()) {
        if (track.costumes.empty() || is_past_spoiler_window(track)) {
            continue;
        }
        for (const auto costume : track.costumes) {
            check(std::ranges::none_of(get_costume_uses(costume, false), [&track](const auto& use) {
                return std::ranges::contains(use.tours, track.concert_short_name); }));
        }
    }
    for (const auto& match : match_costumes("", false)) {
        check(!costume_is_spoiler(match.costume));
    }
}
}

int main()
{
    using namespace boost::ut;
    using namespace std::literals;
    using namespace std::string_view_literals;
    using namespace boost::ut::literals;
    using namespace boost::ut::operators::terse;

    "magic_enum sees every ConcertTour"_test = [] {
        /* ConcertTour is sequential from 0, so the last value fixes the count */
        constexpr auto tours = magic_enum::enum_values<ConcertTour>();
        static_assert(magic_enum::enum_integer(tours.back()) + 1 == magic_enum::enum_count<ConcertTour>());
        expect(eq(magic_enum::enum_name(tours.front()), "MIKUFES09"sv));
    };

    "Every concert series needs to exist"_test = [] {
        auto concert_series_exists = [](const SetlistTrack& track) -> bool { return std::ranges::contains(get_concerts(), track.concert_short_name, &Concert::short_name); };
        expect(std::ranges::all_of(get_setlists(), concert_series_exists)) << [&] {
            return magic_enum::enum_name(std::ranges::find_if_not(get_setlists(), concert_series_exists)->concert_short_name); };
    };

    "Every song needs to exist"_test = [] {
        constexpr auto song_exists = [](const SetlistTrack& track) constexpr -> bool { return lookup_song_strict(track.song, track.producer).has_value(); };
        expect(std::ranges::all_of(get_setlists(), song_exists)) << [&] {
            return std::ranges::find_if_not(get_setlists(), song_exists)->song; };
    };

    "Every setlist position in a series must exist."_test = [] {
        auto setlist_positions_skipped = [](const Concert& concert) -> bool {
            auto tracks = get_setlists() | tables::make_needle_filter<&SetlistTrack::concert_short_name>(concert.short_name) | std::ranges::to<std::vector>();
            std::ranges::stable_sort(tracks, {}, &SetlistTrack::pos);
            auto rng = std::views::slide(tracks, 2);
            for (auto pair : rng) {
                auto it = std::ranges::begin(pair);
                auto first = it->pos;
                auto second = (++it)->pos;
                if ((second - first) > 1)
                    return true;
            }
            return false;
        };
        expect(std::ranges::none_of(get_concerts(), setlist_positions_skipped)) << [&] {
            return magic_enum::enum_name(std::ranges::find_if(get_concerts(), setlist_positions_skipped)->short_name);
        };
    };

    "next live uses per-city dates"_test = [] {
        using namespace std::chrono;
        const sys_seconds now = sys_days{2026y/11/11};

        const auto next = next_live_event(now);
        expect(fatal(next.has_value()));
        expect(next->tour == ConcertTour::ME2026EU) << magic_enum::enum_name(next->tour);
        expect(eq("London"sv, next->city));

        const auto next_mwy = next_live_event(now, ConcertTour::MWY2026);
        expect(fatal(next_mwy.has_value()));
        expect(eq("Chengdu"sv, next_mwy->city));
    };

    "every past concert has shows, on its dates"_test = [] {
        using namespace std::chrono;
        for (const auto& concert : get_concerts()) {
            const auto shows = get_shows(concert.short_name);
            const auto name = magic_enum::enum_name(concert.short_name);
            if (sys_days{concert.date} < floor<days>(system_clock::now())) {
                expect(not shows.empty()) << name;
            }
            for (const auto& show : shows) {
                const year_month_day date{floor<days>(show.start_time.get_local_time())};
                expect(date >= concert.date && date <= concert.last_date.value_or(concert.date)) << show_key(show);
                expect(show.time_known || show.start_time.get_sys_time() < system_clock::now()) << show_key(show);
            }
        }
    };

    "setlists and shows have the same variants"_test = [] {
        for (const auto& track : get_setlists()) {
            expect(std::ranges::any_of(get_shows(track.concert_short_name), std::bind_front(played_at, track)))
                << magic_enum::enum_name(track.concert_short_name) << track.pos << track.song << "was at no show";
        }
        for (const auto& show : get_live_events()) {
            const auto setlist = get_setlist(show.tour);
            /* It hasn't been played yet */
            if (setlist.empty()) continue;
            for (const auto variant : show.variants) {
                expect(std::ranges::contains(setlist, std::optional{variant}, &SetlistTrack::variant))
                    << show_key(show) << "has a variant that isn't in the setlist:" << variant;
            }
        }
    };

    "every show has one song at each position"_test = [] {
        using positions = std::set<int>;
        /* Shows that really had none, or more than one, there */
        const auto exceptions = [](const live_event& show, std::string_view key) -> positions {
            switch (show.tour) {
                /* At the matinee another act played four songs numbered 1 to 4 */
                case SANKYUGD: return key == "SANKYUGD/2010-03-09/1" ? positions{1, 2, 3, 4} : positions{};
                /* The evening had one more song in the second encore */
                case SANKYUGDF: return key == "SANKYUGDF/2012-03-09/1" ? positions{29} : positions{};
                /* The last encore was only in Taiwan */
                case MP2012HKTW: return show.city == "Hong Kong" ? positions{25} : positions{};
                /* The evening in Beijing ended early */
                case MWY2018: return key == "MWY2018/2018-10-13/2" ? positions{23, 24, 25} : positions{};
                /* The matinee was three songs shorter */
                case MM2013: return key == "MM2013/2013-08-30/1" ? positions{13, 14, 23} : positions{};
                /* The setlist has the songs of all three parties, 18 each */
                case KAGA14:
                    if (key == "KAGA14/2022-07-07/1") return {7, 9, 13, 14};
                    if (key == "KAGA14/2022-07-08/1") return {7, 10, 11, 12};
                    return {11, 12, 13, 14};
                /* Tokyo had a second Luka song from the other position on two days */
                case MM2019: return key.starts_with("MM2019/2019-08-31") || key.starts_with("MM2019/2019-09-01")
                                 ? positions{15, 16} : positions{};
                default: return {};
            }
        };
        for (const auto& show : get_live_events()) {
            const auto key = show_key(show);
            const auto except = exceptions(show, key);
            const auto played = get_setlist(show);
            for (const int pos : get_setlist(show.tour) | std::views::transform(&SetlistTrack::pos)
                                 | std::ranges::to<std::set>()) {
                const auto songs = std::ranges::count(played, pos, &SetlistTrack::pos);
                /* An exception that is no longer needed should go */
                expect((songs == 1) != except.contains(pos)) << key << "has" << songs << "songs at" << pos;
            }
        }
    };

    "39's Giving Day keeps the order of its two acts"_test = [] {
        const auto shows = get_shows(SANKYUGD);
        expect(fatal(eq(2UZ, shows.size())));
        const auto played = get_setlist(shows.front());
        expect(eq(43UZ, played.size()));
        expect(eq(17, played[16].pos));
        expect(eq("Tell Me!! The Magical Lyric"sv, played[17].song));
        expect(eq(18, played[21].pos));
        /* The evening was without the other act */
        expect(eq(39UZ, get_setlist(shows.back()).size()));
    };

    "shows have unique keys and labels"_test = [] {
        std::set<std::string> keys, labels;
        for (const auto& show : get_live_events()) {
            const auto key = show_key(show);
            expect(keys.insert(key).second) << key;
            expect(labels.insert(show_label(show)).second) << key << show_label(show);
            const auto found = lookup_show(key);
            expect(found && found->start_time.get_sys_time() == show.start_time.get_sys_time()) << key;
        }
        for (const auto wrong : {""sv, "ME2025"sv, "ME2025/2025-11-30/2"sv, "NOPE/2025-11-30/1"sv}) {
            expect(not lookup_show(wrong)) << wrong;
        }
    };

    "show labels"_test = [] {
        const auto label = [](std::string_view key) {
            return lookup_show(key).transform(show_label).value_or("no such show");
        };
        expect(eq("Miku Expo 2026 EU, Brussels"s, label("ME2026EU/2026-11-14/1")));
        expect(eq("Miku Expo 2025, Seoul Day 2"s, label("ME2025/2025-11-30/1")));
        expect(eq("Magical Mirai 2026, Tokyo Night 3"s, label("MM2026/2026-08-30/2")));
        expect(eq("Magical Mirai 2020, Osaka Day 1 Show 2"s, label("MM2020/2020-11-28/2")));
        expect(eq("Magical Mirai 2020, Tokyo Day 1"s, label("MM2020/2020-12-18/1")));
        expect(eq("Magical Mirai 2024, Fukuoka Night 2"s, label("MM2024/2024-08-18/2")));
        /* The only show that day, but in the evening */
        expect(eq("Magical Mirai 2021, Osaka Night 1"s, label("MM2021/2021-10-22/1")));
        expect(eq("Japan Tour 2023 Thunderbolt, Nagoya Night"s, label("Thunderbolt/2023-02-23/2")));
        expect(eq("Lady Gaga's artRAVE"s, label("GAGA/2014-05-06/1")));
        expect(eq("Miku Expo 2021 Online, Show 3"s, label("ME2021/2021-06-06/3")));
        expect(eq("Coachella 2024, Week 2"s, label("Coachella24/2024-04-19/1")));
    };

    "concert"_test = [] {
        auto c = get_setlists()[0];
        expect(eq(1, c.pos));
        expect(eq(MIKUFES09, c.concert_short_name));
        auto song = lookup_song(c.song);
        expect(eq("MOSAIC.WAV×ika"sv, song->producer));
    };

    "setlist"_test = [] {
        auto rng = get_setlist("ME2014IN");
        expect(eq(ME2014IN, std::ranges::begin(rng)->concert_short_name));
        expect(eq("Senbonzakura"sv, lookup_song(std::ranges::begin(rng)->song)->romanji_name.value()));
    };

    "setlist case insensitive"_test = [] {
        auto rng = get_setlist("me2014in");
        expect(eq(ME2014IN, std::ranges::begin(rng)->concert_short_name));
        expect(eq("Senbonzakura"sv, lookup_song(std::ranges::begin(rng)->song)->romanji_name.value()));
    };

    "match concerts"_test = [] {
        auto vec = match_concerts("2014");
        expect(eq(3UZ, vec.size()));
        expect(eq(ME2014IN, vec[0].short_name));
    };

    "no match concert"_test = [] {
        auto resp = lookup_concert("this does not exist");
        expect(not(resp));
    };

    "casefold concert"_test = [] {
        auto resp = lookup_concert("me2014in");
        expect(resp.has_value());
        resp = lookup_concert("ME2014IN");
        expect(resp.has_value());
        resp = lookup_concert("mm10th sapporo");
        expect(resp.has_value());
        expect(resp->short_name == MM10Sapporo);
    };

    "all"_test = [] {
        for (auto track : get_setlists()) {
            auto song = lookup_song(track.song, track.producer);
            if (!song.has_value()) {
                expect(eq(""sv, track.song));
            }
        }
    };

    "Check the case!"_test = [] {
        for (auto track : get_setlists()) {
            auto song = lookup_song(track.song, track.producer);
            if (song) {
                expect(eq(song->name, track.song));
            }
        }
    };

    "every song should have a frequency"_test = [] {
        // Actually, some songs are defined but not in a setlist yet.
        /*
        auto song_has_frequency = [&](const auto& song) { return std::ranges::find(song_frequencies, song.name, &song_frequency::song_name) != std::ranges::end(song_frequencies); };
        expect(std::ranges::all_of(songs, song_has_frequency)) << [&] {
            return std::ranges::find_if_not(songs, song_has_frequency)->name; };
        */
    };

    "setlist: find_song_for_track by name"_test = [] {
        auto result = find_song_for_track({ME2018NA, 4, "Ageage Again"});
        expect(result.has_value());
        expect(eq("Mitchie M"sv, result->producer));
    };

    "setlist: find_song_for_track with matching producer"_test = [] {
        auto result = find_song_for_track({ME2018NA, 4, "Ageage Again", "Mitchie M"});
        expect(result.has_value());
        expect(eq("Ageage Again"sv, result->name));
    };

    "setlist: find_song_for_track wrong producer returns no_match"_test = [] {
        auto result = find_song_for_track({ME2018NA, 4, "Ageage Again", "wrongP"});
        expect(not result.has_value());
        expect(eq(result.error(), make_error_code(songbot_error::no_match)));
    };

    "setlist: find_song_for_track nonexistent song returns no_match"_test = [] {
        auto result = find_song_for_track({ME2014IN, 1, "this does not exist"});
        expect(not result.has_value());
        expect(eq(result.error(), make_error_code(songbot_error::no_match)));
    };

    "setlist: song_is_concert_track: true for concert song"_test = [] {
        auto song = lookup_song("Over Flow(er)");
        expect(song.has_value());
        expect(song_is_concert_track(*song));
    };

    "setlist: song_is_concert_track: true for song in many concerts"_test = [] {
        auto song = lookup_song("Electric Angel");
        expect(song.has_value());
        expect(song_is_concert_track(*song));
    };

    "setlist: song_is_concert_track: false for song not in any concert"_test = [] {
        auto song = lookup_song("I'll Outrun You For Good♪");
        expect(song.has_value());
        expect(not song_is_concert_track(*song));
    };

    /* Of tours that are over, and without counting the matches, so that a new
     * concert doesn't break it */
    "Tours are found by name, year, city and venue"_test = [] {
        const std::chrono::sys_seconds now = std::chrono::sys_days{2026y/12/27};
        const auto finds = [now](std::string_view text, ConcertTour tour) {
            return std::ranges::contains(match_tours(text, now), tour);
        };
        expect(finds("seoul 2025", ME2025));
        expect(finds("  2025, SEOUL ", ME2025));
        expect(not finds("seoul 2024", ME2025));
        expect(finds("mirai 2024 fukuoka", MM2024));
        expect(not finds("mirai 2024 fukuoka", MM2025));
        expect(finds("mm2024", MM2024));
        expect(finds("gaga", GAGA));
        expect(finds("düsseldorf", ME2024EU));
        expect(finds("dusseldorf", ME2024EU));
        expect(finds("dussel", ME2024EU));
        expect(finds("brussels", ME2024EU));
        expect(not finds("brussels", ME2025));
        expect(finds("makuhari", MM2025));
        expect(match_tours("this does not exist", now).empty());
    };

    "The latest tour is offered first"_test = [] {
        const std::chrono::sys_seconds now = std::chrono::sys_days{2026y/12/27};
        const auto tours = match_tours("", now);
        expect(not tours.empty());
        expect(std::ranges::is_sorted(tours, std::greater{}, [now](ConcertTour tour) {
            return get_started_shows(tour, now).back().start_time.get_sys_time();
        }));
    };

    "Only tours and shows that have started are offered"_test = [] {
        for (const auto tour : magic_enum::enum_values<ConcertTour>()) {
            const auto shows = get_shows(tour);
            if (shows.empty()) {
                continue;
            }
            const auto first = shows.front().start_time.get_sys_time();
            expect(std::ranges::contains(match_tours(tour_title(tour), first), tour)) << tour_label(tour);
            expect(not std::ranges::contains(match_tours("", first - 1s), tour)) << tour_label(tour);
            expect(get_started_shows(tour, first - 1s).empty());
            const auto started = get_started_shows(tour, shows.back().start_time.get_sys_time());
            /* Every show is there, or is an airing of one that is */
            std::size_t airings = 0;
            for (const auto& show : started) {
                airings += get_airings(show).size();
            }
            expect(eq(shows.size(), airings)) << tour_label(tour);
            for (const auto& show : get_started_shows(tour, first)) {
                expect(show.start_time.get_sys_time() <= first);
            }
        }
    };

    "Airings of an online show are one show"_test = [] {
        for (const auto tour : {ME2021, MEREWIND, GALAXY2020}) {
            const auto started = get_started_shows(tour, std::chrono::sys_seconds::max());
            expect(fatal(eq(1UZ, started.size()))) << tour_label(tour);
            expect(eq(tour_title(tour), std::string_view(show_name(started.front()))));
        }
        const auto third = lookup_show("ME2021/2021-06-06/3");
        expect(fatal(third.has_value()));
        expect(eq("Miku Expo 2021 Online"s, show_name(*third)));
        const auto airings = get_airings(*third);
        expect(eq(3UZ, airings.size()));
        expect(eq("ME2021/2021-06-06/1"s, show_key(airings.front())));
        /* Two shows a day with an audience are two shows */
        const auto night = lookup_show("MM2024/2024-08-18/2");
        expect(fatal(night.has_value()));
        expect(eq(1UZ, get_airings(*night).size()));
        expect(eq("Fukuoka Night 2"s, show_name(*night)));
    };

    "Shows that played a song"_test = [] {
        const auto always = std::chrono::sys_seconds::max();
        const auto shows_with = [](std::span<const SetlistTrack> tracks, std::chrono::sys_seconds now) {
            return get_shows_played(tracks, now) | std::views::transform(show_key) | std::ranges::to<std::vector>();
        };
        expect(get_shows_played({}, always).empty());

        /* Every show has the songs without a variant, and only some have the others */
        const auto setlist = get_setlist(ME2026NA);
        const auto common = std::ranges::find(setlist, std::optional<std::string_view>{}, &SetlistTrack::variant);
        const auto varied = std::ranges::find(setlist, std::optional{"Set A"sv}, &SetlistTrack::variant);
        expect(fatal(common != setlist.end() and varied != setlist.end()));
        const auto started = get_started_shows(ME2026NA, always);
        expect(eq(started.size(), get_shows_played(std::span(&*common, 1), always).size()));
        const auto set_a = get_shows_played(std::span(&*varied, 1), always);
        expect(not set_a.empty());
        expect(lt(set_a.size(), started.size()));
        expect(std::ranges::all_of(set_a, [&](const auto& show) { return played_at(*varied, show); }));

        /* Once, though it played both */
        const std::array both{*common, *varied};
        expect(eq(started.size(), shows_with(both, always).size()));
        expect(eq(started.size(), (shows_with(both, always) | std::ranges::to<std::set>()).size()));

        /* Only what has started */
        const auto first = started.front().start_time.get_sys_time();
        expect(shows_with(both, first - 1s).empty());
        expect(eq(1UZ, shows_with(both, first).size()));

        /* One show, aired three times */
        const auto online = get_setlist(ME2021);
        expect(eq(1UZ, shows_with(online, always).size()));
    };

    "Airings are merged into the first"_test = [] {
        const std::set<std::string> merged{"ME2021/2021-06-06/1", "MM2024/2024-08-18/2", "nonsense"};
        expect(merge_airings({"ME2021/2021-06-06/1", "ME2021/2021-06-06/3", "MM2024/2024-08-18/2", "nonsense"}) == merged);
        expect(merge_airings({}).empty());
    };

    /* What the statistics should be made of, found another way */
    const auto sung_at = [](const live_event& show) {
        std::set<std::pair<std::string_view, std::string_view>> sung;
        for (const auto& track : get_setlist(show)) {
            const auto song = find_song_for_track(track);
            expect(fatal(song.has_value())) << track.song;
            if (song->singer != NO_VIRTUAL_SINGER) {
                sung.emplace(song->name, song->producer);
            }
        }
        return sung;
    };
    constexpr auto always = std::chrono::sys_seconds::max();

    "Statistics of no shows"_test = [=] {
        for (const auto& keys : {std::set<std::string>{}, std::set{"nonsense"s}}) {
            const auto stats = get_attendance_stats(keys, always, true);
            expect(eq(0UZ, stats.shows));
            expect(eq(0UZ, stats.tours));
            expect(eq(0UZ, stats.cities));
            expect(eq(0UZ, stats.songs_heard));
            expect(eq(0UZ, stats.different_songs));
            expect(stats.singers.empty());
            expect(gt(stats.songs_ever_played, 0UZ));
            expect(eq(stats.songs_ever_played, get_missed_songs(keys, always, true).size()));
            expect(get_attended_debuts(keys, always).empty());
        }
    };

    "Statistics of some shows"_test = [=] {
        const auto shows = get_started_shows(MM2024, always);
        const auto& show = shows.front();
        const auto sung = sung_at(show);
        const auto one = get_attendance_stats({show_key(show)}, always, true);
        expect(eq(1UZ, one.shows));
        expect(eq(1UZ, one.tours));
        expect(eq(1UZ, one.cities));
        expect(eq(sung.size(), one.songs_heard));
        expect(eq(sung.size(), one.different_songs));
        const auto missed = get_missed_songs({show_key(show)}, always, true);
        expect(eq(one.songs_ever_played, one.different_songs + missed.size()));
        expect(std::ranges::is_sorted(missed, std::greater{}, &song_plays::shows));
        expect(std::ranges::is_sorted(one.singers, std::greater{}, &std::pair<Singer, std::size_t>::second));

        /* A duet is there for each singer */
        std::size_t parts = 0, counted = 0;
        for (const auto& [name, producer] : sung) {
            parts += static_cast<std::size_t>(std::popcount(std::to_underlying(lookup_song_strict(name, producer)->singer)));
        }
        for (const auto& [singer, count] : one.singers) {
            counted += count;
        }
        expect(eq(parts, counted));

        /* Two shows of the same setlist */
        const auto other = std::ranges::find_if(shows | std::views::drop(1), [&](const auto& s) { return sung_at(s) == sung; });
        expect(fatal(other != shows.end()));
        const auto two = get_attendance_stats({show_key(show), show_key(*other)}, always, true);
        expect(eq(2UZ, two.shows));
        expect(eq(1UZ, two.tours));
        expect(eq(2 * sung.size(), two.songs_heard));
        expect(eq(sung.size(), two.different_songs));

        /* Not before it starts */
        const auto early = get_attendance_stats({show_key(show)}, show.start_time.get_sys_time() - 1s, true);
        expect(eq(0UZ, early.shows));
    };

    "Songs count once a show, and only with a virtual singer"_test = [=] {
        /* Has a reprise */
        const auto festival = get_started_shows(MIKUFES09, always).front();
        expect(eq(sung_at(festival).size(), get_attendance_stats({show_key(festival)}, always, true).songs_heard));
        expect(lt(sung_at(festival).size(), get_setlist(festival).size()));

        /* Has pieces of Kodo's own */
        const auto kodo = get_started_shows(KODO2018, always).front();
        const auto stats = get_attendance_stats({show_key(kodo)}, always, true);
        expect(eq(sung_at(kodo).size(), stats.songs_heard));
        expect(lt(stats.songs_heard, get_setlist(kodo).size()));
        const auto missed = get_missed_songs({show_key(kodo)}, always, true);
        expect(std::ranges::none_of(missed, [](const auto& p) { return p.song.singer == NO_VIRTUAL_SINGER; }));

        /* One show, aired three times */
        const auto online = get_attendance_stats({"ME2021/2021-06-06/1", "ME2021/2021-06-06/3"}, always, true);
        expect(eq(1UZ, online.shows));
        expect(eq(0UZ, online.cities));
    };

    "Singers are listed only if they were heard"_test = [=] {
        const auto listed = [](const attendance_stats& stats, Singer singer) {
            return std::ranges::contains(stats.singers, singer, &std::pair<Singer, std::size_t>::first);
        };
        for (const auto tour : magic_enum::enum_values<ConcertTour>()) {
            for (const auto& show : get_started_shows(tour, always)) {
                const auto stats = get_attendance_stats({show_key(show)}, always, true);
                for (const auto singer : {Teto, Gumi}) {
                    const bool sang = std::ranges::any_of(sung_at(show), [singer](const auto& song) {
                        return (lookup_song_strict(song.first, song.second)->singer & singer) != 0;
                    });
                    expect(eq(sang, listed(stats, singer))) << show_key(show);
                }
            }
        }
        const auto blooming = get_attendance_stats({show_key(get_started_shows(Blooming, always).front())}, always, true);
        expect(listed(blooming, Teto));
        expect(std::ranges::all_of(blooming.singers, [](const auto& s) { return s.second > 0; }));
    };

    "Whoever attended every show heard it all"_test = [=] {
        std::set<std::string> keys;
        for (const auto& show : get_live_events()) {
            keys.insert(show_key(show));
        }
        const auto stats = get_attendance_stats(keys, always, true);
        expect(eq(stats.songs_ever_played, stats.different_songs));
        expect(get_missed_songs(keys, always, true).empty());

        const auto debuts = get_attended_debuts(keys, always);
        expect(eq(stats.songs_ever_played, debuts.size()));
        std::set<std::pair<std::string_view, std::string_view>> names;
        for (const auto& [song, show] : debuts) {
            expect(names.emplace(song.name, song.producer).second) << song.name;
        }
        expect(std::ranges::is_sorted(debuts, std::greater{}, [](const auto& d) { return d.show.start_time.get_sys_time(); }));

    };

    "Missed songs without a series"_test = [=] {
        using name = std::pair<std::string_view, std::string_view>;
        std::map<name, std::size_t> elsewhere;
        std::set<name> in_china;
        for (const auto tour : magic_enum::enum_values<ConcertTour>()) {
            for (const auto& show : get_started_shows(tour, always)) {
                for (const auto& song : sung_at(show)) {
                    if (lookup_concert(tour)->series == MIKU_WITH_YOU) {
                        in_china.insert(song);
                    } else {
                        ++elsewhere[song];
                    }
                }
            }
        }

        const auto missed = get_missed_songs({}, always, true, {MIKU_WITH_YOU});
        expect(eq(elsewhere.size(), missed.size()));
        expect(lt(missed.size(), get_missed_songs({}, always, true).size()));
        for (const auto& [song, shows] : missed) {
            expect(eq(elsewhere[{song.name, song.producer}], shows)) << song.name;
        }

        /* What was heard in China was heard, though its shows don't count */
        const auto show = get_started_shows(MWY2024, always).front();
        const auto heard = sung_at(show);
        const auto rest = get_missed_songs({show_key(show)}, always, true, {MIKU_WITH_YOU});
        expect(lt(rest.size(), missed.size()));
        expect(std::ranges::none_of(rest, [&](const auto& p) { return heard.contains({p.song.name, p.song.producer}); }));

        const auto all = magic_enum::enum_values<ConcertSeries>() | std::ranges::to<std::set>();
        expect(get_missed_songs({}, always, true, all).empty());
    };

    "The Taiwan matinee of 2016 had two other songs"_test = [] {
        const auto shows = get_shows(ME2016TW);
        expect(eq(shows.size(), 3uz)) << fatal;
        for (const auto [i, day] : std::views::enumerate(std::array{false, true, false})) {
            const auto setlist = get_setlist(shows[i]);
            const auto has = [&](std::string_view song) { return std::ranges::contains(setlist, song, &SetlistTrack::song); };
            expect(eq(setlist.size(), 26uz));
            expect(has("Deep-Sea Girl") == day && has("Tokyo Teddy Bear") == day);
            expect(has("Love is War") != day && has("Meltdown") != day);
        }
    };

    "Costumes"_test = [] {
        const auto worn = [](ConcertTour tour, std::string_view song) {
            const auto setlist = get_setlist(tour);
            const auto it = std::ranges::find(setlist, song, &SetlistTrack::song);
            return it == setlist.end() ? std::vector<Costume>{} : it->costumes | std::ranges::to<std::vector>();
        };
        using enum Costume;
        expect(std::ranges::equal(worn(MP2011Tokyo, "Colorful × Melody"),
                                  std::array{MIKU_COLORFUL_GUMDROP, RIN_CHEERFUL_CANDY}));
        expect(worn(MIKUFES09, "Dear").empty());

        /* Any number of them, and the rest of the track stays */
        constexpr auto track = SetlistTrack{ MM2024, 3, "Song", "Producer", "Set A" }
            .wearing({MIKU_CUTE, RIN_CUTE, LEN_ULTIMATE, LUKA_V4X, MEIKO_V3, KAITO_V3});
        static_assert(track.costumes.size() == 6 && track.costumes[1] == RIN_CUTE);
        static_assert(track.pos == 3 && track.variant == "Set A");

        for (const auto& t : get_setlists()) {
            const std::set<Costume> different { std::from_range, t.costumes };
            expect(eq(different.size(), t.costumes.size())) << t.song;
        }
    };

    "Series can be told apart"_test = [] {
        std::set<std::string_view> titles;
        for (const auto series : magic_enum::enum_values<ConcertSeries>()) {
            expect(titles.insert(series_title(series)).second) << magic_enum::enum_name(series);
        }
    };

    "A debut counts at any show of its tour"_test = [=] {
        const auto shows = get_started_shows(MM2024, always);
        std::set<std::pair<std::string_view, std::string_view>> before;
        for (const auto& show : get_live_events()) {
            if (show.start_time.get_sys_time() < shows.front().start_time.get_sys_time()) {
                before.insert_range(sung_at(show));
            }
        }
        /* The first show, the last, and both */
        const auto first = show_key(shows.front()), last = show_key(shows.back());
        for (const auto& keys : {std::set{first}, std::set{last}, std::set{first, last}}) {
            std::set<std::pair<std::string_view, std::string_view>> expected;
            for (const auto& key : keys) {
                expected.insert_range(sung_at(*lookup_show(key)));
            }
            std::erase_if(expected, [&before](const auto& song) { return before.contains(song); });
            expect(not expected.empty());

            const auto debuts = get_attended_debuts(keys, always);
            expect(eq(expected.size(), debuts.size()));
            for (const auto& [song, show] : debuts) {
                expect(expected.contains({song.name, song.producer})) << song.name;
                expect(keys.contains(show_key(show))) << song.name;
            }
        }
        /* Heard at both, it is listed with the first */
        const auto both = get_attended_debuts({first, last}, always);
        expect(std::ranges::any_of(both, [&](const auto& d) { return show_key(d.show) == first; }));

        /* Not on a later tour */
        for (const auto& debut : get_attended_debuts({show_key(get_started_shows(MM2025, always).front())}, always)) {
            expect(not before.contains({debut.song.name, debut.song.producer})) << debut.song.name;
        }
    };

    "Attended shows that played a song"_test = [=] {
        const auto keys_of = [](std::span<const live_event> shows) {
            return shows | std::views::transform(show_key) | std::ranges::to<std::vector>();
        };
        const auto song_of = [](const SetlistTrack& track) { return find_song_for_track(track).value(); };

        /* Any song that both tours played at every show */
        const auto earlier = get_started_shows(MM2024, always).front();
        const auto later = get_started_shows(MM2025, always).front();
        const auto before = get_setlist(earlier), after = get_setlist(later);
        const auto both = std::ranges::find_if(after, [&](const auto& track) {
            return std::ranges::any_of(before, [&](const auto& t) { return exact_song_track_match(song_of(track), t); });
        });
        expect(fatal(both != after.end()));
        const auto song = song_of(*both);
        const auto first = show_key(earlier), last = show_key(later);

        expect(get_attended_plays(song, {}, always).empty());
        expect(get_attended_plays(song, {"nonsense"s}, always).empty());
        expect(keys_of(get_attended_plays(song, {first}, always)) == std::vector{first});
        expect(keys_of(get_attended_plays(song, {first, last}, always)) == std::vector{last, first});
        /* Not before it starts */
        expect(keys_of(get_attended_plays(song, {first, last}, later.start_time.get_sys_time() - 1s)) == std::vector{first});

        /* Only the matinee had it */
        const auto taiwan = get_shows(ME2016TW);
        const auto matinee = get_setlist(taiwan[1]);
        const auto girl = std::ranges::find(matinee, "Deep-Sea Girl"sv, &SetlistTrack::song);
        expect(fatal(girl != matinee.end()));
        expect(get_attended_plays(song_of(*girl), {show_key(taiwan[0]), show_key(taiwan[2])}, always).empty());
        expect(keys_of(get_attended_plays(song_of(*girl), {show_key(taiwan[0]), show_key(taiwan[1])}, always)) ==
               std::vector{show_key(taiwan[1])});

        /* One show, aired three times */
        const auto online = song_of(get_setlist(ME2021).front());
        expect(keys_of(get_attended_plays(online, {"ME2021/2021-06-06/1", "ME2021/2021-06-06/3"}, always)) ==
               std::vector{"ME2021/2021-06-06/1"s});
    };

    /* /attended offers them in menus, whose options can have 100 characters */
    "Tours and their shows can be told apart"_test = [] {
        std::set<std::string> labels;
        for (const auto tour : magic_enum::enum_values<ConcertTour>()) {
            const auto label = tour_label(tour);
            expect(labels.insert(label).second) << label;
            expect(le(label.size(), 100UZ)) << label;
            expect(tour_from_string(tour_to_string(tour)) == tour) << label;
            std::set<std::string> names;
            for (const auto& show : get_started_shows(tour, std::chrono::sys_seconds::max())) {
                const auto name = show_name(show);
                expect(names.insert(name).second) << show_key(show) << name;
                expect(le(name.size(), 100UZ)) << name;
                expect(le(show_key(show).size(), 100UZ)) << name;
            }
        }
    };

    "Finding costumes"_test = find_costumes_by_names;

    "What costumes were worn for"_test = describe_costumes;

    "Costumes on a tour that is a spoiler"_test = hide_spoiler_costumes;

    /* This was just used for some research
    "in out"_test = [] {
        auto in = { MIKU_EXPO }; //, SNOW_MIKU, JAPAN_TOUR, MIKUNOPOLIS };
        auto out = { Mikunopolis, ME2014LANY, ME2016NA, ME2018NA, ME2024NA, ME2025, ME2021, ME2023VR };


        std::set<std::string_view> songs;
        for ( auto series : in ) {
            for ( auto concert : std::views::filter(concerts, [series](const auto &c) { return c.series == series; })) {
                for ( auto track : std::views::filter(setlists, [concert](const auto &t) { return t.concert_short_name == concert.short_name; } ))
                {
                    songs.insert(track.song);
                }
            }
        }

        for ( auto concert : out ) {
            for ( auto track : std::views::filter(setlists, [concert](const auto &t) { return t.concert_short_name == concert; } ))
            {
                auto it = songs.find(track.song);
                if (it == songs.end()) continue;
                songs.erase(it);
            }
        }

        auto s = std::views::join_with(songs, "\n"sv) | std::ranges::to<std::string>();

        expect(eq(3Z, std::ranges::distance(songs)));
        expect(eq(""sv, s));
    };
    */
    return 0;
}
