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
/* The pictures of the costumes. Apart from the module costumes, so that only
   what shows them has to link them. src/gen/costume_pictures.cpp has the data. */
export module costumes.pictures;

import std;
import costumes;
export import costumes.picture_data;

/* Null if there is none, or if it hasn't been fetched yet */
export [[nodiscard]] const costume_picture* find_costume_picture(Costume costume);
