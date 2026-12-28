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
/* The costumes that were worn at the concerts. The table is in
   costumes-table.cpp, the pictures are in the module costumes.pictures. */
export module costumes;

import std;
import songs;

/* A new one also needs its row in costumes-table.cpp, at the same place.
   Don't store the numbers: they change when one is added in between. */
export enum class Costume : std::uint16_t
{
    MIKU_AGITATION,
    MIKU_AMBIVALENCE,
    MIKU_AMERICANA,
    MIKU_ANGEL,
    MIKU_ARIFURE,
    MIKU_AVANT_GARDE,
    MIKU_BRILLIANT_BUTTERFLY,
    MIKU_CELEBRATION,
    MIKU_COLORFUL_GUMDROP,
    MIKU_CONFLICTED,
    MIKU_DE_MONSTAR,
    MIKU_DEEP_SEA_GIRL,
    MIKU_DIMENSIONAL,
    MIKU_GOTHIC,
    MIKU_APPEND,
    MIKU_BUTTERFLY,
    MIKU_CUTE,
    MIKU_SWIMWEAR,
    MIKU_HEART_HUNTER,
    MIKU_HIGH_FEVER,
    MIKU_HONEY_WHIP,
    MIKU_INFINITY,
    MIKU_JERSEY,
    MIKU_KITTY_CAT,
    MIKU_LITTLE_RED,
    MIKU_MAGICAL_MIRAI,
    MIKU_MAGICIAN,
    MIKU_METEORITE,
    MIKU_NATURAL,
    MIKU_PANSY,
    MIKU_PIERRETTA,
    MIKU_PIRATE,
    MIKU_PIZZICATO,
    MIKU_PLUG_IN,
    MIKU_POWDER,
    MIKU_PRINCESS_BLANCHE,
    MIKU_PUNK,
    MIKU_RASPBERRYISM,
    MIKU_REGRET,
    MIKU_RIBBON_GIRL,
    MIKU_ROCKIN_STONE,
    MIKU_SAIHATE,
    MIKU_SILENT_VOICE,
    MIKU_SIREN,
    MIKU_SNOW_2010,
    MIKU_SNOW_2014,
    MIKU_SNOW_2015,
    MIKU_SNOW_2016,
    MIKU_SNOW_2017,
    MIKU_SNOW_2018,
    MIKU_SNOW_2019,
    MIKU_SPIRITUAL,
    MIKU_STAR_VOCALIST,
    MIKU_SUPREME,
    MIKU_TWINKLE_STAR,
    MIKU_ULTIMATE,
    MIKU_VINTAGE_DRESS,
    MIKU_WHITE_DRESS,
    MIKU_WHITE_GOWN,
    MIKU_YELLOW,

    RIN_BLACK_STAR,
    RIN_BURNING_STONE,
    RIN_CHEERFUL_CANDY,
    RIN_CUTE,
    RIN_LYRICAL_STAR,
    RIN_MAGIC_CHEF,
    RIN_PATISSIER_GRETEL,
    RIN_REACTOR,
    RIN_SCISSORS,
    RIN_ULTIMATE,

    LEN_BLUE_MOON,
    LEN_LIGHTNING_STONE,
    LEN_PATISSIER_HANSEL,
    LEN_ULTIMATE,
    LEN_WHITE_EDGE,

    LUKA_AMOUR,
    LUKA_FRESH_STAR,
    LUKA_HARD_ROCK,
    LUKA_IZAYOI,
    LUKA_BLOSSOM,
    LUKA_CONFLICT,
    LUKA_V4X,
    LUKA_SUCCESSOR,

    MEIKO_BLUE_CRYSTAL,
    MEIKO_LORELEI,
    MEIKO_V3,
    MEIKO_PASSION_STAR,
    MEIKO_SCARLET,
    MEIKO_STRAWBERRY_WITCH,
    MEIKO_ULTIMATE,

    KAITO_GUILTY,
    KAITO_V3,
    KAITO_MYSTERIOUS_BUTTERFLY,
    KAITO_PRINCE_BLANC,
    KAITO_REQUIEM,
    KAITO_SCHOOL_UNIFORM_PARKA,
};

export enum class CostumeOrigin : std::uint8_t
{
    PROJECT_DIVA, // A module of the games, Project mirai's included
    KEY_VISUAL,   // Of the concert
    MUSIC_VIDEO,
    CONCERT,      // Made for the concerts in another way
    CONTEST,
};

export struct CostumeInfo
{
    Costume id;
    Singer singer; // One. For a duet a track has several costumes.
    std::string_view name;
    std::string_view name_ja;
    CostumeOrigin origin;
    std::string_view page_url; // For people: a wiki, a video, whatever tells about it
    /* `vocadb-scraper costumes` fetches it into res/. Empty if there is none. */
    std::string_view picture_url;
};

/* In the order of the enum */
export extern const std::span<const CostumeInfo> costumes;
export [[nodiscard]] const CostumeInfo& costume_info(Costume costume);

/* What a picture is filed under: a hash (FNV-1a) of its URL. So a costume
   whose URL was changed has no picture until the new one is fetched, and never
   the old one. tools/vocadb-missing.py computes the same. */
export [[nodiscard]] constexpr std::uint64_t
costume_picture_key(std::string_view url)
{
    std::uint64_t hash = 0xcbf29ce484222325;
    for (const char c : url) {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= 0x100000001b3;
    }
    return hash;
}
