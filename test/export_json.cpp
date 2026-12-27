import std;
import boost.ut;
import nlohmann.json;
import songs;
import concerts;
import games;

#include "export_json.hpp"

int main()
{
    using namespace boost::ut;
    using namespace std::literals;
    using json = nlohmann::json;

    const auto files = export_json::export_all();
    std::map<std::string, json> parsed;
    std::string shows_inc;
    for (const auto& f : files) {
        if (f.name.ends_with(".json"))
            parsed[f.name] = json::parse(f.contents);
        else if (f.name == "shows.inc")
            shows_inc = f.contents;
    }

    "Every file parses and carries the schema version"_test = [&] {
        expect(eq(6UZ, files.size()));
        expect(eq(5UZ, parsed.size()));
        for (const auto& [name, j] : parsed) {
            expect(eq(export_json::schema_version, j.at("schema_version").get<int>())) << name;
            expect(j.at("data").is_array()) << name;
        }
    };

    "Output is deterministic"_test = [&] {
        const auto again = export_json::export_all();
        for (auto [a, b] : std::views::zip(files, again))
            expect(a.contents == b.contents) << a.name;
    };

    "Record counts match the source arrays"_test = [&] {
        expect(eq(songs.size(), parsed["songs.json"]["data"].size()));
        expect(eq(concerts.size(), parsed["concerts.json"]["data"].size()));
        expect(eq(get_live_events().size(), parsed["events.json"]["data"].size()));
        expect(eq(diva_tracks.size(), parsed["diva.json"]["data"].size()));
        expect(eq(sekai_tracks.size(), parsed["sekai.json"]["data"].size()));

        std::size_t tracks = 0;
        for (const auto& c : parsed["concerts.json"]["data"])
            tracks += c.at("setlist").size();
        expect(eq(setlists.size(), tracks));
    };

    "Setlist positions are contiguous"_test = [&] {
        for (const auto& c : parsed["concerts.json"]["data"]) {
            std::vector<int> positions;
            for (const auto& t : c.at("setlist"))
                positions.push_back(t.at("pos").get<int>());
            std::ranges::sort(positions);
            auto [first, last] = std::ranges::unique(positions);
            positions.erase(first, last);
            for (auto [i, pos] : std::views::enumerate(positions))
                expect(eq(static_cast<int>(i) + 1, pos)) << c.at("tour").get<std::string>();
        }
    };

    "Every event time zone resolves"_test = [&] {
        for (const auto& e : parsed["events.json"]["data"]) {
            const auto tz = e.at("tz").get<std::string>();
            expect(nothrow([&] { (void)std::chrono::locate_zone(tz); })) << tz;
        }
    };

    "Event times"_test = [&] {
        const auto& events = parsed["events.json"]["data"];
        auto london = std::ranges::find_if(events, [](const json& e) { return e.at("vocadb_event_id") == 12222; });
        expect(fatal(london != events.end()));
        expect(eq("ME2026EU"s, london->at("tour").get<std::string>()));
        expect(eq("2026-11-12T20:00:00"s, london->at("start_local").get<std::string>()));
        expect(eq("2026-11-12T20:00:00Z"s, london->at("start_utc").get<std::string>()));
        expect(eq(1794513600LL, london->at("start_unix").get<long long>()));
        expect(eq("Europe/London"s, london->at("tz").get<std::string>()));
        expect(eq(120, london->at("duration_minutes").get<int>()));
        expect(eq("London"s, london->at("city").get<std::string>()));
    };

    "Event time zones keep their linked names"_test = [&] {
        /* Europe/Amsterdam is a tzdb link to Europe/Brussels */
        const auto& events = parsed["events.json"]["data"];
        auto amsterdam = std::ranges::find_if(events, [](const json& e) { return e.at("vocadb_event_id") == 12224; });
        expect(fatal(amsterdam != events.end()));
        expect(eq("Europe/Amsterdam"s, amsterdam->at("tz").get<std::string>()));
        expect(eq("Amsterdam"s, amsterdam->at("city").get<std::string>()));
    };

    "Events say what they played"_test = [&] {
        const auto& events = parsed["events.json"]["data"];
        auto seoul = std::ranges::find_if(events, [](const json& e) { return e.at("key") == "ME2025/2025-11-30/1"; });
        expect(fatal(seoul != events.end()));
        expect(eq("Miku Expo 2025, Seoul Day 2"s, seoul->at("label").get<std::string>()));
        expect(eq(json::array({"Set A"}), seoul->at("variants")));
        expect(not seoul->contains("online"));
        expect(not seoul->contains("location_link"));
    };

    "Setlist tracks resolve to VocaDB ids"_test = [&] {
        const auto& c = parsed["concerts.json"]["data"];
        auto me14in = std::ranges::find_if(c, [](const json& j) { return j.at("tour") == "ME2014IN"; });
        expect(fatal(me14in != c.end()));
        const auto& first = me14in->at("setlist").at(0);
        expect(eq(1, first.at("pos").get<int>()));
        expect(first.contains("song_vocadb_id"));
    };

    "Singers are an array of names"_test = [&] {
        const auto& s = parsed["songs.json"]["data"];
        auto senbon = std::ranges::find_if(s, [](const json& j) { return j.value("romaji_name", "") == "Senbonzakura"; });
        expect(fatal(senbon != s.end()));
        expect(eq(json::array({"Miku"}), senbon->at("singers")));
    };

    "Songs carry their VocaDB publish date"_test = [&] {
        const auto& s = parsed["songs.json"]["data"];
        auto dancehall = std::ranges::find_if(s, [](const json& j) { return j.value("vocadb_id", 0) == 20; });
        expect(fatal(dancehall != s.end()));
        expect(eq("2010-05-18"s, dancehall->value("publish_date", ""s)));

        std::size_t dated = 0;
        for (const auto& j : s) {
            if (!j.contains("publish_date"))
                continue;
            ++dated;
            const auto d = j.at("publish_date").get<std::string>();
            std::chrono::year_month_day ymd;
            std::istringstream in{d};
            in >> std::chrono::parse("%F", ymd);
            expect(!in.fail() && ymd.ok() && d.size() == 10) << d;
        }
        expect(gt(dated, s.size() / 2)) << "most songs have a VocaDB date";
    };

    "shows.inc has one initializer per live event"_test = [&] {
        std::size_t initializers = 0;
        for (auto pos = shows_inc.find("{.tour = "); pos != std::string::npos;
             pos = shows_inc.find("{.tour = ", pos + 1))
            ++initializers;
        const auto since = std::ranges::count_if(parsed["events.json"]["data"], [](const json& e) {
            return e.at("start_local").get<std::string>() >= "2026-03-20";
        });
        expect(eq(static_cast<std::size_t>(since), initializers));
        expect(not shows_inc.contains("ME2025"sv)) << "mikuexpocountdown doesn't know the earlier tours";
        expect(shows_inc.contains(
            "{.tour = \"ME2026EU\", .vocadb_id = 12222, .city = \"London\", .venue = \"The O2\", .tz = \"Europe/London\",\n"
            " .start = local_days{2026y/11/12} + 20h, .duration = 120min},\n"sv));
        expect(shows_inc.contains("+ 16h + 30min"sv)) << "Magical Mirai's 16:30 show";
    };

    "shows.inc is ASCII"_test = [&] {
        expect(std::ranges::all_of(shows_inc, [](unsigned char c) { return c < 0x80; }));
        /* Düsseldorf */
        expect(shows_inc.contains("\"D\\303\\274sseldorf\""sv));
    };
}
