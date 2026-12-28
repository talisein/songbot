/*
    Songbot: Hatsune Miku Concert Database for Discord
    Copyright (C) 2026  Andrew Potter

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

#pragma once

import std;

namespace export_json {

constexpr int schema_version = 1;

struct file
{
    /* e.g. "songs.json" */
    std::string name;
    /* serialized JSON, newline terminated */
    std::string contents;
};

/* Serializes every published dataset. Output is deterministic: the same
 * source data always produces byte-identical files. */
std::vector<file> export_all();

struct picture
{
    /* As in costumes.json, e.g. "costumes/c54c9909eee576be.webp" */
    std::string name;
    std::span<const std::uint8_t> data;
};

/* The pictures that costumes.json refers to */
std::vector<picture> export_pictures();

}
