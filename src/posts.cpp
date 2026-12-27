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
module posts;

import std;
import nlohmann.json;

std::string
format_parameters(const post_parameters& parameters)
{
    auto object = nlohmann::json::object();
    for (const auto& [name, value] : parameters) {
        object[name] = value;
    }
    return object.dump();
}

std::optional<post_parameters>
parse_parameters(std::string_view json)
{
    const auto object = nlohmann::json::parse(json, nullptr, false /* no exceptions */);
    if (!object.is_object()) {
        return std::nullopt;
    }
    post_parameters parameters;
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (!it.value().is_string()) {
            return std::nullopt;
        }
        parameters[it.key()] = it.value().get<std::string>();
    }
    return parameters;
}

std::string
shorten(std::string_view text, std::string_view note, std::size_t limit)
{
    while (!text.empty() && text.size() + note.size() >= limit) {
        text.remove_suffix(1); // a newline, if the last line has one
        const auto newline = text.rfind('\n');
        text = text.substr(0, newline == text.npos ? 0 : newline + 1);
    }
    return std::format("{}{}", text, note);
}

std::optional<std::uint64_t>
message_id_from(std::string_view response_body)
{
    const auto message = nlohmann::json::parse(response_body, nullptr, false /* no exceptions */);
    if (!message.is_object() || !message.contains("id") || !message["id"].is_string()) {
        return std::nullopt;
    }
    const auto text = message["id"].get<std::string>();
    const auto end = text.data() + text.size();
    std::uint64_t id = 0;
    if (auto [ptr, ec] = std::from_chars(text.data(), end, id); ec != std::errc{} || ptr != end) {
        return std::nullopt;
    }
    return id;
}

void
recent_posts::add(post p)
{
    std::scoped_lock lock{mutex};
    const auto key = next_key++;
    for (const auto& message : p.messages) {
        key_of_message.insert_or_assign(message.id, key);
    }
    posts.emplace(key, std::move(p));
    if (posts.size() > capacity) {
        const auto oldest = posts.begin();
        for (const auto& message : oldest->second.messages) {
            key_of_message.erase(message.id);
        }
        posts.erase(oldest);
    }
}

std::vector<post>
recent_posts::in_channel(std::uint64_t channel_id) const
{
    std::scoped_lock lock{mutex};
    return posts | std::views::values |
        std::views::filter([&](const post& p) { return p.channel_id == channel_id; }) |
        std::ranges::to<std::vector>();
}

void
recent_posts::forget(std::uint64_t message_id)
{
    std::scoped_lock lock{mutex};
    const auto it = key_of_message.find(message_id);
    if (it == key_of_message.end()) {
        return;
    }
    const auto entry = posts.find(it->second);
    key_of_message.erase(it);
    std::erase_if(entry->second.messages, [&](const post_message& m) { return m.id == message_id; });
    if (entry->second.messages.empty()) {
        posts.erase(entry);
    }
}

void
recent_posts::forget_channel(std::uint64_t channel_id)
{
    std::scoped_lock lock{mutex};
    std::erase_if(posts, [&](const auto& entry) {
        const post& p = entry.second;
        if (p.channel_id != channel_id) {
            return false;
        }
        for (const auto& message : p.messages) {
            key_of_message.erase(message.id);
        }
        return true;
    });
}

bool
channel_checks::begin(std::uint64_t channel_id)
{
    std::scoped_lock lock{mutex};
    const auto [it, inserted] = running.try_emplace(channel_id, false);
    if (!inserted) {
        it->second = true;
    }
    return inserted;
}

bool
channel_checks::again(std::uint64_t channel_id)
{
    std::scoped_lock lock{mutex};
    const auto it = running.find(channel_id);
    if (it == running.end()) {
        return false;
    }
    if (it->second) {
        it->second = false;
        return true;
    }
    running.erase(it);
    return false;
}
