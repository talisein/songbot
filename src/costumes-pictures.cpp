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
module costumes.pictures;

import std;
import costumes;

const costume_picture*
find_costume_picture(Costume costume)
{
    const auto url = costume_info(costume).picture_url;
    if (url.empty()) return nullptr;
    const auto it = std::ranges::find(costume_pictures, costume_picture_key(url), &costume_picture::key);
    return it == costume_pictures.end() || it->data.empty() ? nullptr : std::to_address(it);
}
