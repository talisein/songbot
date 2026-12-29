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
module commands;

import std;
import magic_enum;
import :factories;
import :song_card;
import bot;
import concerts;
import costumes;
import costumes.pictures;
import dpp;
import markup;
import prometheus;
import songbot.errors;
import songs;
import text;

namespace
{
    using namespace std::literals;

    /* What a singer wore, and for which songs */
    class module_command : public iface_command
    {
    public:
        explicit module_command(context& ctx) noexcept;

        dpp::slashcommand get_command() override;
        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        dpp::task<std::expected<void, std::error_code>> post(const dpp::interaction_create_t& event, Costume costume,
                                                             bool spoilers_ok);
        dpp::task<std::expected<void, std::error_code>> ask_which(const dpp::slashcommand_t& event,
                                                                  std::span<const costume_match> matches, bool spoilers_ok);

        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
        prometheus::Counter* ac_success_counter;
        prometheus::Counter* ac_no_match_counter;
        prometheus::Counter* ac_failure_counter;
        prometheus::Histogram* autocomplete_latency;
    };

    /* A ) in the URL would end the link */
    std::string
    link_to_costume(const CostumeInfo& info)
    {
        std::string url;
        for (const char c : info.page_url) {
            if (c == '(') {
                url += "%28";
            } else if (c == ')') {
                url += "%29";
            } else {
                url += c;
            }
        }
        return std::format("[{}]({})", text::escape_markdown(info.name, true), url);
    }

    std::string
    describe_use(const costume_use& use, Singer singer)
    {
        auto line = std::format("{}\n-# {}", use.song,
                                use.tours | std::views::transform(tour_label) | std::views::join_with(" · "sv)
                                    | std::ranges::to<std::string>());
        for (const auto other : use.others) {
            const auto& info = costume_info(other);
            if (info.singer == singer) {
                line += std::format("\n-# Also in {}", text::escape_markdown(info.name));
            } else {
                line += std::format("\n-# With {} in {}", magic_enum::enum_name(info.singer), text::escape_markdown(info.name));
            }
        }
        return line;
    }

    dpp::message
    make_card(Costume costume, bool spoilers_ok)
    {
        const auto& info = costume_info(costume);
        auto title = std::format("**{}** {}", link_to_costume(info), singer_to_emoji(info.singer));
        if (!info.name_ja.empty() && info.name_ja != info.name) {
            title += std::format("\n-# {}", text::escape_markdown(info.name_ja));
        }
        std::string worn;
        for (const auto& use : get_costume_uses(costume, spoilers_ok)) {
            worn += std::format("{}{}", worn.empty() ? "" : "\n", describe_use(use, info.singer));
        }

        auto msg = dpp::message().set_flags(dpp::message_flags::m_using_components_v2).suppress_embeds(true);
        song_card_component card;
        card.set_title(std::move(title));
        card.set_left(worn.empty() ? "-# I don't know of a song it was worn for"s : std::move(worn));
        if (const auto* picture = find_costume_picture(costume)) {
            const std::string_view data{reinterpret_cast<const char*>(picture->data.data()), picture->data.size()};
            card.set_image(std::format("{:016x}.{}", picture->key, picture->file_ext), picture->mime_type, data);
        }
        card.apply_to(msg);
        return msg;
    }
}

module_command::module_command(context& ctx) noexcept :
    iface_command(ctx, "module", "What the singers wore, and for which songs")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "module"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "module"}, {"result", "failure"}});

    ac_success_counter = &ctx.autocompletion_counter->Add({{"event", "module"}, {"result", "success"}});
    ac_no_match_counter = &ctx.autocompletion_counter->Add({{"event", "module"}, {"result", "no-match"}});
    ac_failure_counter = &ctx.autocompletion_counter->Add({{"event", "module"}, {"result", "failure"}});

    prometheus::Histogram::BucketBoundaries buckets {0.0001, 0.00025, 0.0005, 0.001, 0.0025, 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1.0};
    prometheus::Labels labels {{"command", "module"}};
    autocomplete_latency = &ctx.autocomplete_latency->Add(labels, buckets);
}

dpp::slashcommand
module_command::get_command()
{
    auto command = iface_command::get_command();
    auto option = dpp::command_option(dpp::co_string, "name", "Name of a module or a song, e.g. Honey Whip or Vegetable Juice", true);
    option.set_auto_complete(true);
    command.add_option(std::move(option));
    return command;
}

dpp::task<std::expected<void, std::error_code>>
module_command::post(const dpp::interaction_create_t& event, Costume costume, bool spoilers_ok)
{
    std::vector<dpp::message> messages(1, make_card(costume, spoilers_ok));
    post_parameters parameters;
    parameters["module"] = std::string{magic_enum::enum_name(costume)};
    co_return co_await post_publicly(event, std::move(messages), ctx, cmd_name, std::move(parameters), success_counter,
                                     failure_counter);
}

/* Only the user sees the menu. What they pick is posted, and the menu goes away. */
dpp::task<std::expected<void, std::error_code>>
module_command::ask_which(const dpp::slashcommand_t& event, std::span<const costume_match> matches, bool spoilers_ok)
{
    const auto id = ctx->keygen();
    auto menu = dpp::component().set_type(dpp::cot_selectmenu).set_id(id).set_placeholder("Which one?");
    for (const auto& match : matches | std::views::take(AUTOCOMPLETE_MAX_CHOICES)) {
        menu.add_select_option(dpp::select_option(costume_match_label(match, spoilers_ok),
                                                  std::string{magic_enum::enum_name(match.costume)}));
    }
    auto question = std::format("I know {} modules like that.", matches.size());
    if (matches.size() > AUTOCOMPLETE_MAX_CHOICES) {
        question += std::format(" These are the first {}.", AUTOCOMPLETE_MAX_CHOICES);
    }
    auto msg = dpp::message(question).set_flags(dpp::message_flags::m_ephemeral);
    msg.add_component(dpp::component().add_component(menu));
    if (auto e = co_await handle_reply(event.co_reply(msg), ctx, nullptr, failure_counter); !e) {
        co_return e;
    }

    auto result = co_await dpp::when_any{
        event.owner->co_sleep(5 * 60),
        event.owner->on_select_click.when([id](const auto& pick) { return pick.custom_id == id; })};
    std::expected<void, std::error_code> posted;
    if (result.index() == 1) {
        const dpp::select_click_t pick = result.get<1>();
        const auto costume = pick.values.empty() ? std::nullopt : magic_enum::enum_cast<Costume>(pick.values.front());
        if (costume) {
            posted = co_await post(pick, *costume, spoilers_ok);
        }
    }
    co_await handle_reply(event.co_delete_original_response(), ctx, nullptr, nullptr);
    co_return posted;
}

dpp::task<std::expected<void, std::error_code>>
module_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto name = std::get<std::string>(event.get_parameter("name"));
    const bool spoilers_ok = co_await co_spoilers_ok(event, ctx);

    /* What the autocompletion sends */
    if (const auto costume = magic_enum::enum_cast<Costume>(name); costume && (spoilers_ok || !costume_is_spoiler(*costume))) {
        co_return co_await post(event, *costume, spoilers_ok);
    }

    const auto matches = find_costumes(name, spoilers_ok);
    if (matches.size() == 1) {
        co_return co_await post(event, matches.front().costume, spoilers_ok);
    }
    if (!matches.empty()) {
        co_return co_await ask_which(event, matches, spoilers_ok);
    }

    auto text = "I'm sorry, I don't know a module or a song by that name"s;
    if (const auto song = lookup_song(name)) {
        text = std::format("I don't know of a special costume for {}. It may still have had one: my list has gaps.",
                           text::escape_markdown(song->name));
    }
    const auto msg = dpp::message(text).set_flags(dpp::message_flags::m_ephemeral);
    const auto e = co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
    co_return std::unexpected(e.error_or(songbot_error::no_match));
}

/* This has to answer at once, so it can't look up whether spoilers are fine in the
 * channel, and never has any */
std::expected<dpp::interaction_response, std::error_code>
module_command::on_autocomplete(const dpp::autocomplete_t& event)
{
    const auto start = std::chrono::high_resolution_clock::now();
    const auto focused = std::ranges::find_if(event.options, &dpp::command_option::focused);
    const auto* typed = focused == event.options.end() ? nullptr : std::get_if<std::string>(&focused->value);
    if (!typed) {
        ac_failure_counter->Increment();
        return std::unexpected(songbot_error::autocomplete_no_focused_option);
    }

    const auto matches = match_costumes(*typed, false);
    auto resp = dpp::interaction_response(dpp::ir_autocomplete_reply);
    for (const auto& match : matches | std::views::take(AUTOCOMPLETE_MAX_CHOICES)) {
        resp.add_autocomplete_choice(dpp::command_option_choice(costume_match_label(match, false),
                                                                std::string{magic_enum::enum_name(match.costume)}));
    }
    const auto end = std::chrono::high_resolution_clock::now();
    autocomplete_latency->Observe(std::chrono::duration_cast<std::chrono::duration<double>>(end - start).count());
    if (matches.empty()) {
        ac_no_match_counter->Increment();
        return std::unexpected(songbot_error::autocomplete_no_match);
    }
    ac_success_counter->Increment();
    return resp;
}

std::unique_ptr<iface_command>
make_module_command(context& ctx)
{
    return std::make_unique<module_command>(ctx);
}
