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
    /* Of what Discord was last sent, to know when to edit it. Not known for a
     * message stored before there was this. */
    std::optional<std::uint64_t> content_hash;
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

/* The reverse, or nothing if it isn't an object of strings */
export std::optional<post_parameters> parse_parameters(std::string_view json);

/* FNV-1a. Stored, so unlike std::hash it has to be the same in every build. To
 * hash several strings, pass on the hash of those before. */
export constexpr std::uint64_t
hash_content(std::string_view text, std::uint64_t hash = 0xcbf29ce484222325)
{
    for (const char c : text) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3;
    }
    return hash;
}

/* The text with the note after it, without as many of its last lines as it takes
 * to stay below the limit in bytes */
export std::string shorten(std::string_view text, std::string_view note, std::size_t limit);

/* The ID in the message object that Discord answers with, if it is one */
export std::optional<std::uint64_t> message_id_from(std::string_view response_body);

/* The latest posts since the bot started. Any thread can use it. */
export class recent_posts
{
public:
    static constexpr std::size_t capacity = 1000;

    /* Drops the oldest post if there are too many */
    void add(post p);

    /* Oldest first */
    std::vector<post> in_channel(std::uint64_t channel_id) const;

    /* For a deleted message. The others keep their numbers. */
    void forget(std::uint64_t message_id);

    void forget_channel(std::uint64_t channel_id);

private:
    mutable std::mutex mutex;
    std::uint64_t next_key = 0;
    std::map<std::uint64_t, post> posts; // oldest first
    std::unordered_map<std::uint64_t, std::uint64_t> key_of_message;
};

/* Makes checks of the same channel run one after the other: with two at once, the
 * one with the older answer could finish last. A check that is asked for during
 * another is made up for by the running one, which starts over. */
export class channel_checks
{
public:
    /* Whether to check now. If not, a running check has been told. */
    bool begin(std::uint64_t channel_id);

    /* After each check: whether to do another. If not, it is over. */
    bool again(std::uint64_t channel_id);

private:
    std::mutex mutex;
    std::map<std::uint64_t, bool> running; // and whether to start over
};
