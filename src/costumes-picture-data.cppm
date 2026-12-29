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
/* What is in src/gen/costume_pictures.cpp. Apart from costumes.pictures, because
   it is in a shared library that shouldn't change with anything else. */
export module costumes.picture_data;

import std;

export struct costume_picture
{
    std::uint64_t key; // costume_picture_key() of the URL it was fetched from
    std::string_view mime_type;
    std::string_view file_ext;
    std::span<const std::uint8_t> data;
};

export extern const std::span<const costume_picture> costume_pictures;
