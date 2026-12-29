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
/* Which costumes were worn for which songs, and searching them by either */
module concerts;

import std;
import magic_enum;
import costumes;
import songs;
import text;

namespace {
    /* An index in `songs` */
    using song_index = std::int64_t;

    struct worn_track
    {
        const SetlistTrack* track;
        song_index song;
    };

    /* The tracks that each costume was worn for, the latest first */
    const std::map<Costume, std::vector<worn_track>>&
    worn_tracks()
    {
        static const auto by_costume = [] {
            std::map<Costume, std::vector<worn_track>> tracks;
            for (const auto& track : setlists | std::views::reverse) {
                if (track.costumes.empty()) {
                    continue;
                }
                const auto song = find_song_for_track(track);
                if (!song) {
                    continue;
                }
                const auto it = std::ranges::find_if(songs, [&song](const Song& other) {
                    return other.name == song->name && other.producer == song->producer;
                });
                for (const auto costume : track.costumes) {
                    tracks[costume].emplace_back(&track, it - songs.begin());
                }
            }
            return tracks;
        }();
        return by_costume;
    }

    std::vector<worn_track>
    get_worn_tracks(Costume costume, bool include_spoilers)
    {
        const auto it = worn_tracks().find(costume);
        if (it == worn_tracks().end()) {
            return {};
        }
        return it->second | std::views::filter([include_spoilers](const worn_track& worn) {
            return include_spoilers || is_past_spoiler_window(*worn.track);
        }) | std::ranges::to<std::vector>();
    }

    struct costume_names
    {
        Costume costume;
        std::string name;
        std::string name_ja;
    };

    /* Casefolded, in the order of the table */
    const std::vector<costume_names>&
    casefolded_names()
    {
        static const auto names = costumes | std::views::transform([](const CostumeInfo& info) {
            return costume_names{info.id, text::to_nfkc_casefold(info.name), text::to_nfkc_casefold(info.name_ja)};
        }) | std::ranges::to<std::vector>();
        return names;
    }

    bool
    is_named(const Song& song, auto&& predicate)
    {
        return predicate(song.cf_name) || (song.cf_romanji_name && predicate(*song.cf_romanji_name)) ||
            (song.cf_jp_name && predicate(*song.cf_jp_name));
    }

    /* Those worn for one of the songs, in the order of the songs */
    std::vector<costume_match>
    costumes_of_songs(std::span<const song_index> wanted, bool include_spoilers)
    {
        std::map<song_index, std::vector<Costume>> by_song;
        for (const auto costume : worn_tracks() | std::views::keys) {
            for (const auto& worn : get_worn_tracks(costume, include_spoilers)) {
                auto& found = by_song[worn.song];
                if (!std::ranges::contains(found, costume)) {
                    found.push_back(costume);
                }
            }
        }
        std::vector<costume_match> matches;
        for (const auto song : wanted) {
            const auto it = by_song.find(song);
            if (it == by_song.end()) {
                continue;
            }
            for (const auto costume : it->second) {
                if (!std::ranges::contains(matches, costume, &costume_match::costume)) {
                    matches.emplace_back(costume, songs[song]);
                }
            }
        }
        return matches;
    }
}

std::vector<costume_use>
get_costume_uses(Costume costume, bool include_spoilers)
{
    std::vector<costume_use> uses;
    std::vector<song_index> indices;
    for (const auto& [track, song] : get_worn_tracks(costume, include_spoilers)) {
        auto i = std::ranges::find(indices, song) - indices.begin();
        if (i == std::ranges::ssize(indices)) {
            indices.push_back(song);
            uses.emplace_back(songs[song]);
        }
        auto& use = uses[i];
        if (!std::ranges::contains(use.tours, track->concert_short_name)) {
            use.tours.push_back(track->concert_short_name);
        }
        for (const auto other : track->costumes) {
            if (other != costume && !std::ranges::contains(use.others, other)) {
                use.others.push_back(other);
            }
        }
    }
    return uses;
}

bool
costume_is_spoiler(Costume costume)
{
    return worn_tracks().contains(costume) && get_worn_tracks(costume, false).empty();
}

std::vector<costume_match>
match_costumes(std::string_view needle, bool include_spoilers)
{
    const auto cf_needle = text::to_nfkc_casefold(needle);
    std::vector<costume_match> matches, contained;
    for (const auto& [costume, name, name_ja] : casefolded_names()) {
        if (!include_spoilers && costume_is_spoiler(costume)) {
            continue;
        }
        if (name.starts_with(cf_needle) || name_ja.starts_with(cf_needle)) {
            matches.emplace_back(costume);
        } else if (name.contains(cf_needle) || name_ja.contains(cf_needle)) {
            contained.emplace_back(costume);
        }
    }
    if (cf_needle.empty()) {
        std::ranges::stable_sort(matches, std::greater{}, [include_spoilers](const costume_match& match) {
            return get_worn_tracks(match.costume, include_spoilers).size();
        });
        return matches;
    }
    matches.append_range(contained);

    auto found = match_songs_indexed(needle);
    std::ranges::stable_partition(found, [&cf_needle](const auto& song) {
        return is_named(std::get<1>(song), [&cf_needle](std::string_view name) { return name.starts_with(cf_needle); });
    });
    const auto wanted = found | std::views::transform([](const auto& song) { return std::get<0>(song); })
        | std::ranges::to<std::vector<song_index>>();
    for (auto& match : costumes_of_songs(wanted, include_spoilers)) {
        if (!std::ranges::contains(matches, match.costume, &costume_match::costume)) {
            matches.push_back(std::move(match));
        }
    }
    return matches;
}

std::vector<costume_match>
find_costumes(std::string_view name, bool include_spoilers)
{
    const auto cf_name = text::to_nfkc_casefold(name);
    if (cf_name.empty()) {
        return {};
    }
    auto matches = match_costumes(name, include_spoilers);
    std::vector<costume_match> exact;
    for (const auto& [costume, cf, cf_ja] : casefolded_names()) {
        if ((cf == cf_name || cf_ja == cf_name) && std::ranges::contains(matches, costume, &costume_match::costume)) {
            exact.emplace_back(costume);
        }
    }
    if (!exact.empty()) {
        return exact;
    }
    if (std::ranges::any_of(matches, [](const costume_match& match) { return !match.song; })) {
        return matches;
    }
    /* So that "Melt" isn't answered with what was worn for "Meltdown" */
    if (const auto song = lookup_song(name)) {
        const auto it = std::ranges::find_if(songs, [&song](const Song& other) {
            return other.name == song->name && other.producer == song->producer;
        });
        return costumes_of_songs(std::array{song_index{it - songs.begin()}}, include_spoilers);
    }
    return matches;
}

std::string
costume_match_label(const costume_match& match, bool include_spoilers)
{
    const auto& info = costume_info(match.costume);
    auto label = std::format("{} ({})", info.name, magic_enum::enum_name(info.singer));
    /* Some are named after their song */
    if (match.song && match.song->name != info.name) {
        return std::format("{} → {}", match.song->name, label);
    }
    const auto uses = get_costume_uses(match.costume, include_spoilers);
    if (uses.size() == 1) {
        label += std::format(" · {}", uses.front().song.name);
    } else if (!uses.empty()) {
        label += std::format(" · {} songs", uses.size());
    }
    return label;
}
