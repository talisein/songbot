import std;
import boost.ut;
import songs;
import concerts;
import songbot.errors;
import tables;
import magic_enum;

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
