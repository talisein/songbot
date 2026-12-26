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

module;

export module songbot.errors;

import std;

export enum class songbot_error : int
{
    invalid_config_file,
    missing_api_token,
    autocomplete_no_match,
    no_match,
    multiple_matches,
    autocomplete_no_focused_option,
    reply_failure,
    explosion,
    http_error_400,
    http_error_404,
    lvchart_week_parse_error,
    setlist_not_populated,
    lvchart_no_songs,
    database_failure,
};

export class songbot_error_category : public std::error_category {
public:
    const char* name() const noexcept override
    {
        return "songbot_errors";
    }

    std::string message(int ev) const override
    {
        using namespace std::literals;
        switch (static_cast<songbot_error>(ev)) {
            case songbot_error::invalid_config_file:
                return "Configuration file is invalid"s;
            case songbot_error::missing_api_token:
                return "No Discord bot API token was provided in the configuration"s;
            case songbot_error::autocomplete_no_match:
                return "No match for autocompletion"s;
            case songbot_error::no_match:
                return "No match for request"s;
            case songbot_error::multiple_matches:
                return "Multiple matches for request"s;
            case songbot_error::autocomplete_no_focused_option:
                return "Autocompletion requested but no passed option was focused"s;
            case songbot_error::reply_failure:
                return "Received error when trying to reply"s;
            case songbot_error::explosion:
                return "💥💥💥"s;
            case songbot_error::http_error_400:
                return "HTTP Error > 400"s;
            case songbot_error::http_error_404:
                return "HTTP Error 404 Not Found"s;
            case songbot_error::lvchart_week_parse_error:
                return "Failed to parse lvchart week date from sheetName"s;
            case songbot_error::setlist_not_populated:
                return "Setlist has not been populated yet"s;
            case songbot_error::lvchart_no_songs:
                return "Latest lvchart has no charting songs"s;
            case songbot_error::database_failure:
                return "Unexpected failure in the database"s;
        }
        return std::format("Unknown songbot error code {}", ev);
    }
};

export const std::error_category& get_songbot_error_category() noexcept
{
    static const songbot_error_category instance;
    return instance;
}

export namespace std {
    template <>
    struct is_error_code_enum<songbot_error> : public true_type {};
}

export std::error_code make_error_code(songbot_error e) noexcept
{
    return { std::to_underlying(e), get_songbot_error_category() };
}
