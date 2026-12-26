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
/* What the bot posted in public, and as which command, so that a post can be
 * recognized when somebody pins it */
export module posts;

import std;

/* A long reply is sent as several messages */
export struct post_message
{
    std::uint64_t id;
    int number; // from 1
    bool pinned = false;
};

export struct post
{
    std::string command;
    std::string parameters; // from format_parameters()
    std::uint64_t channel_id;
    std::uint64_t guild_id; // 0 in a DM
    std::vector<post_message> messages; // by number, without the deleted ones
};

export using post_parameters = std::map<std::string, std::string>;

/* As a JSON object, with the keys in order */
export std::string format_parameters(const post_parameters& parameters);

/* The ID in the message object that Discord answers with, if it is one */
export std::optional<std::uint64_t> message_id_from(std::string_view response_body);

/* The latest posts since the bot started. Any thread can use it. */
export class recent_posts
{
public:
    static constexpr std::size_t capacity = 1000;

    /* Drops the oldest post if there are too many */
    void add(post p);

    /* The post that this message is part of */
    std::optional<post> find(std::uint64_t message_id) const;

    /* For a deleted message. The others keep their numbers. */
    void forget(std::uint64_t message_id);

private:
    mutable std::mutex mutex;
    std::uint64_t next_key = 0;
    std::map<std::uint64_t, post> posts; // oldest first
    std::unordered_map<std::uint64_t, std::uint64_t> key_of_message;
};
