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
/* /setlist, /setlistlast, which adds when each song was last played, and
 * /setlistmodules, which adds what was worn for it */
module commands;

import std;
import magic_enum;
import :factories;
import :setlist_message;
import bot;
import dpp;
import prometheus;
import songs;
import concerts;
import costumes;
import text;
import songbot.errors;

namespace {
    class setlist_command : public iface_command {
    public:
        setlist_command(context& ctx, std::string_view cmd_name, std::string_view cmd_desc, line_suffix suffix) noexcept;

        dpp::slashcommand get_command() override;
        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;
        std::vector<dpp::message> render_post(const post_parameters& parameters, std::size_t max_messages) override;

    private:
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete_impl(const dpp::autocomplete_t& event);
        dpp::task<std::expected<void, std::error_code>> reply_multimessage(const dpp::slashcommand_t& event, const Concert& concert);

        const line_suffix suffix;

        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
        prometheus::Counter* reveal_success_counter;
        prometheus::Counter* reveal_failure_counter;
        prometheus::Counter* ac_success_counter;
        prometheus::Counter* ac_no_match_counter;
        prometheus::Counter* ac_failure_counter;
    };

    /* The song's last appearance before this concert */
    std::string previous_appearance(const Concert& concert, const SetlistTrack&, const Song& song)
    {
        /* Drop the concerts that occurred after the requested concert... */
        auto rng = std::views::drop_while(std::views::reverse(setlists), [&](const auto &track)
        {
            return track.concert_short_name != concert.short_name;
        /* Drop the tracks for the requested concert... */
        }) | std::views::drop_while([&](const auto &track)
        {
            return track.concert_short_name == concert.short_name;
        /* Match the remaining cases where the song name matches */
        }) | std::views::filter([&](const auto &track)
        {
            return track.song == song.name;
        });

        if (std::ranges::empty(rng)) {
            return " **LIVE DEBUT**";
        }
        return std::format(" *Previous: {}*", tour_to_string(std::ranges::begin(rng)->concert_short_name));
    }

    /* Says whose they are, unless only the one singing it changed */
    std::string modules_worn(const Concert&, const SetlistTrack& track, const Song& song)
    {
        const bool say_whose = std::ranges::any_of(track.costumes, [&song](Costume costume) {
            return costume_info(costume).singer != song.singer;
        });
        std::string worn;
        for (const auto costume : track.costumes) {
            const auto& info = costume_info(costume);
            worn += std::format("{}*{}*", worn.empty() ? " — " : ", ", text::escape_markdown(info.name));
            if (say_whose) {
                worn += std::format(" ({})", magic_enum::enum_name(info.singer));
            }
        }
        return worn;
    }
}

setlist_command::setlist_command(context& ctx, std::string_view cmd_name, std::string_view cmd_desc, line_suffix suffix) noexcept :
    iface_command(ctx, cmd_name, cmd_desc),
    suffix(suffix)
{
    success_counter        = &ctx.slashcommand_counter->Add({{"command", std::string(cmd_name)}, {"result", "success"}, {"visibility", "ephemeral"}});
    failure_counter        = &ctx.slashcommand_counter->Add({{"command", std::string(cmd_name)}, {"result", "failure"}, {"visibility", "ephemeral"}});
    reveal_success_counter = &ctx.slashcommand_counter->Add({{"command", std::string(cmd_name)}, {"result", "success"}, {"visibility", "public"}});
    reveal_failure_counter = &ctx.slashcommand_counter->Add({{"command", std::string(cmd_name)}, {"result", "failure"}, {"visibility", "public"}});
    ac_success_counter     = &ctx.autocompletion_counter->Add({{"event", std::string(cmd_name)}, {"result", "success"}});
    ac_no_match_counter    = &ctx.autocompletion_counter->Add({{"event", std::string(cmd_name)}, {"result", "no-match"}});
    ac_failure_counter     = &ctx.autocompletion_counter->Add({{"event", std::string(cmd_name)}, {"result", "failure"}});
}

dpp::slashcommand
setlist_command::get_command()
{
    auto cmd = iface_command::get_command();
    auto event_opt = dpp::command_option(dpp::command_option_type::co_string, "event", "Name of event, e.g. ME2014LANY", true);
    event_opt.set_auto_complete(true);
    cmd.add_option(std::move(event_opt));
    return cmd;
}

dpp::task<std::expected<void, std::error_code>>
setlist_command::reply_multimessage(const dpp::slashcommand_t& event,
                                    const Concert& concert)
{
    /* Then there is no cover, unless whoever posts it asks for one */
    const bool spoilers_ok = co_await co_spoilers_ok(event, ctx);
    const bool can_post = can_post_publicly(event, *ctx);
    const auto reveal_click_key = can_post
        ? std::make_optional<std::string>(ctx->keygen())
        : std::nullopt;
    const auto other_cover_click_key = can_post
        ? std::make_optional<std::string>(ctx->keygen())
        : std::nullopt;
    auto headers = get_header_lines(concert);
    auto body_lines = get_setlist_lines(concert, suffix);

    auto first_msgs = setlist_message::build_messages(concert, headers, body_lines, true, reveal_click_key, other_cover_click_key, spoilers_ok);
    if (auto res = co_await reply_and_followup(event, first_msgs, ctx); !res) {
        /* Nothing was sent yet, so tell the user why */
        if (res.error() == make_error_code(songbot_error::setlist_not_populated)) {
            dpp::message m{std::format("I don't have the setlist for {} yet. Check back after the show!", concert.name)};
            m.set_flags(dpp::message_flags::m_ephemeral);
            co_await handle_reply(event.co_reply(m), ctx, nullptr, nullptr);
        }
        co_return res;
    }

    if (!reveal_click_key) {
        co_return {};
    }

    /* Wait for button click or expiration */
    if (auto when_any_result = co_await dpp::when_any{
            event.owner->on_button_click.when([key = *reveal_click_key](const auto& click) {
                return click.custom_id == key;
            }),
            event.owner->on_button_click.when([key = *other_cover_click_key](const auto& click) {
                return click.custom_id == key;
            }),
            event.owner->co_sleep(5 * 60)
        };
        when_any_result.index() == 0 || when_any_result.index() == 1)
    { // Button clicked
        const bool other_cover = when_any_result.index() == 1;
        const bool suppress_spoiler = spoilers_ok != other_cover;
        const dpp::button_click_t click_event = other_cover
            ? when_any_result.get<1>()
            : when_any_result.get<0>();
        auto reveal_msgs = setlist_message::build_messages(concert, headers, body_lines, false, std::nullopt, std::nullopt, suppress_spoiler);
        post_parameters parameters;
        parameters["event"] = tour_to_string(concert.short_name);
        if (suppress_spoiler) {
            parameters["spoiler_cover"] = "false";
        }
        if (auto res = co_await post_publicly(click_event, std::move(reveal_msgs), ctx, cmd_name,
                                              std::move(parameters), nullptr, nullptr); !res) {
            reveal_failure_counter->Increment();
            co_return res;
        }

        auto success_msg = dpp::message().set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral);
        success_msg.add_component_v2(dpp::component().set_type(dpp::cot_text_display).set_content("Setlist posted to channel!"));
        co_return co_await handle_reply(event.co_edit_original_response(success_msg), ctx, reveal_success_counter, reveal_failure_counter);
    } else { // Buttons expiring. Replace the first message without buttons.
        auto expired_msgs = setlist_message::build_messages(concert, headers, body_lines, true, std::nullopt, std::nullopt, spoilers_ok);
        if (std::ranges::empty(expired_msgs)) {
            co_return std::unexpected(make_error_code(songbot_error::setlist_not_populated));
        }
        co_return co_await handle_reply(event.co_edit_original_response(*std::ranges::begin(expired_msgs)), ctx, reveal_success_counter, reveal_failure_counter);
    }

    co_return {};
}

/* The parameters are those that reply_multimessage() posts with, and the messages
 * have to be built the same way */
std::vector<dpp::message>
setlist_command::render_post(const post_parameters& parameters, std::size_t max_messages)
{
    const auto event = parameters.find("event");
    if (event == parameters.end()) {
        return {};
    }
    const auto concert = lookup_concert(std::string_view{event->second});
    if (!concert) {
        return {};
    }
    const auto cover = parameters.find("spoiler_cover");
    const bool suppress_spoiler = cover != parameters.end() && cover->second == "false";
    return setlist_message::build_messages(*concert, get_header_lines(*concert), get_setlist_lines(*concert, suffix),
                                           false, std::nullopt, std::nullopt, suppress_spoiler, max_messages);
}

dpp::task<std::expected<void, std::error_code>>
setlist_command::on_slashcommand(const dpp::slashcommand_t event)
{
    try {
        const auto concert_str = std::get<std::string>(event.get_parameter("event"));
        const auto concert = lookup_concert(concert_str);
        if (!concert) {
            dpp::message m{std::format("I'm sorry, I don't know about a concert named '{}'", concert_str)};
            m.set_flags(dpp::message_flags::m_ephemeral);

            auto res = co_await handle_reply(event.co_reply(m), ctx, success_counter, failure_counter);
            co_return std::unexpected(res.error_or(songbot_error::no_match));
        }

        auto res = co_await reply_multimessage(event, *concert);
        if (res) {
            success_counter->Increment();
        } else {
            failure_counter->Increment();
        }
        co_return res;
    } catch(std::system_error &e) {
        dpp::message m("I have a bug in my programming, so I can't give you that setlist. I'm sorry!");
        m.set_flags(dpp::message_flags::m_ephemeral);
        event.reply(m);
        ctx->log_error("/{}: System Error {}", cmd_name, e.what());
        failure_counter->Increment();
        co_return std::unexpected(e.code());
    } catch (std::bad_variant_access &e) {
        dpp::message m("I have a bug in my programming, so I can't give you that setlist. I'm sorry!");
        m.set_flags(dpp::message_flags::m_ephemeral);
        event.reply(m);
        ctx->log_error("/{}: std::get() {}", cmd_name, e.what());
        failure_counter->Increment();
        co_return std::unexpected(songbot_error::explosion);
    }

    co_return {};
}

std::expected<dpp::interaction_response, std::error_code>
setlist_command::on_autocomplete_impl(const dpp::autocomplete_t& event)
{
    for (const auto& opt : std::views::all(event.options) | std::views::filter(&dpp::command_option::focused)) {
        try {
            std::string uservalue = std::get<std::string>(opt.value);

            auto matches = match_concerts(uservalue);
            if (matches.empty()) {
                return std::unexpected(songbot_error::autocomplete_no_match);
            }

            auto resp = dpp::interaction_response(dpp::ir_autocomplete_reply);
            for (const auto& concert : matches | std::views::take(AUTOCOMPLETE_MAX_CHOICES)) {
                resp.add_autocomplete_choice(dpp::command_option_choice(std::string(tour_to_string(concert.short_name)), std::string(tour_to_string(concert.short_name))));
            }

            return resp;
        } catch (std::bad_variant_access &e) {
            ctx->log_error("/{}: autocomplete error: {}", cmd_name, e.what());
            return std::unexpected(std::make_error_code(std::errc::invalid_argument));
        }
    }

    return std::unexpected(songbot_error::autocomplete_no_focused_option);
}

std::expected<dpp::interaction_response, std::error_code>
setlist_command::on_autocomplete(const dpp::autocomplete_t& event)
{
    auto res = on_autocomplete_impl(event);
    if (res) {
        ac_success_counter->Increment();
    } else {
        bool is_no_match = res.error().category() == get_songbot_error_category() &&
            res.error().value() == std::to_underlying(songbot_error::autocomplete_no_match);
        if (is_no_match) {
            ac_no_match_counter->Increment();
        } else {
            ac_failure_counter->Increment();
        }
    }

    return res;
}

std::unique_ptr<iface_command>
make_setlist_command(context& ctx)
{
    return std::make_unique<setlist_command>(ctx, "setlist", "Full Concert Setlist", nullptr);
}

std::unique_ptr<iface_command>
make_setlistlast_command(context& ctx)
{
    return std::make_unique<setlist_command>(ctx, "setlistlast", "Full Concert Setlist with each song's previous appearance", previous_appearance);
}

std::unique_ptr<iface_command>
make_setlistmodules_command(context& ctx)
{
    return std::make_unique<setlist_command>(ctx, "setlistmodules", "Full Concert Setlist with the modules that were worn",
                                             modules_worn);
}
