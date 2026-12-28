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
import :history;
import bot;
import concerts;
import dpp;
import markup;
import prometheus;
import songs;

namespace
{
    using namespace std::literals;

    /* Songs on a page. The longest fifteen there are still fit in a message. */
    constexpr std::size_t step = 15;

    /* The songs that the user has never heard live, without the series they pick */
    class mymisses_command : public iface_command
    {
    public:
        explicit mymisses_command(context& ctx) noexcept;

        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
    };

    /* Of one message, so that the clicks on it can be told from those on others */
    struct component_ids
    {
        std::string key;

        std::string previous() const { return key + ":previous"; }
        std::string next() const { return key + ":next"; }
        std::string series() const { return key + ":series"; }

        bool has(std::string_view id) const { return id.starts_with(key + ":"); }
    };

    dpp::component
    button(std::string_view label, const std::string& id, bool enabled)
    {
        return dpp::component()
            .set_type(dpp::cot_button)
            .set_style(dpp::cos_primary)
            .set_label(label)
            .set_id(id)
            .set_disabled(!enabled);
    }

    std::string
    describe(std::span<const song_plays> missed, std::size_t page, std::size_t pages, const std::set<ConcertSeries>& without)
    {
        auto text = "**Songs you never heard live:** "s;
        if (missed.empty()) {
            text += without.empty() ? "none, you have heard them all!\n" : "none at the other concerts\n";
        } else {
            text += std::format("{} {}", missed.size(), missed.size() == 1 ? "song" : "songs");
            if (pages > 1) {
                text += std::format(", page {} of {}", page + 1, pages);
            }
            text += '\n';
        }
        if (!without.empty()) {
            std::string names;
            for (const auto series : without) {
                names += std::format("{}{}", names.empty() ? "" : ", ", series_title(series));
            }
            text += std::format("-# Not counting shows of: {}\n", names);
        }
        text += '\n';
        for (const auto& [i, plays] : missed | std::views::enumerate | std::views::drop(page * step) | std::views::take(step)) {
            text += std::format("{}. `{} {}` {}\n", i + 1, plays.shows, plays.shows == 1 ? "show" : "shows", plays.song);
        }
        return text;
    }

    /* Without IDs, there is nothing to click */
    dpp::message
    make_message(std::span<const song_plays> missed, std::size_t page, const std::set<ConcertSeries>& without,
                 const std::optional<component_ids>& ids)
    {
        const auto pages = std::max(1UZ, (missed.size() + step - 1) / step);
        auto message = dpp::message()
            .set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral)
            .suppress_embeds(true);
        message.add_component_v2(
            dpp::component().set_type(dpp::cot_text_display).set_content(describe(missed, page, pages, without)));
        if (!ids) {
            return message;
        }

        if (pages > 1) {
            message.add_component_v2(dpp::component()
                                         .set_type(dpp::cot_action_row)
                                         .add_component_v2(button("Previous", ids->previous(), page > 0))
                                         .add_component_v2(button("Next", ids->next(), page + 1 < pages)));
        }
        constexpr auto all_series = magic_enum::enum_values<ConcertSeries>();
        static_assert(all_series.size() <= 25, "more than a select menu of Discord's can have");
        auto menu = dpp::component()
            .set_type(dpp::cot_selectmenu)
            .set_id(ids->series())
            .set_placeholder("Leave out concert series")
            .set_min_values(0)
            .set_max_values(static_cast<std::uint32_t>(all_series.size()));
        for (const auto series : all_series) {
            menu.add_select_option(dpp::select_option(series_title(series), magic_enum::enum_name(series), "Leave it out")
                                       .set_default(without.contains(series)));
        }
        message.add_component_v2(dpp::component().set_type(dpp::cot_action_row).add_component_v2(menu));
        return message;
    }
}

mymisses_command::mymisses_command(context& ctx) noexcept :
    iface_command(ctx, "mymisses", "Songs you haven't heard at any concert you attended")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "mymisses"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "mymisses"}, {"result", "failure"}});
}

/* Nothing here logs who it is about, or which shows: the privacy policy says so. Nor is
 * it stored which series they left out. */
dpp::task<std::expected<void, std::error_code>>
mymisses_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto attended = co_await co_attended_or_reply(event, ctx, cmd_name, success_counter, failure_counter);
    if (!attended) {
        co_return std::unexpected(attended.error());
    }
    if (!*attended) {
        co_return {};
    }

    const bool spoilers_ok = co_await co_spoilers_ok(event, ctx);
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const component_ids ids{ctx->keygen()};
    std::set<ConcertSeries> without;
    std::size_t page = 0;
    auto missed = get_missed_songs(**attended, now, spoilers_ok, without);
    if (auto e = co_await handle_reply(event.co_reply(make_message(missed, page, without, ids)), ctx, success_counter,
                                       failure_counter); !e) {
        co_return e;
    }

    /* Discord takes edits for 15 minutes after an interaction, so the last one
     * is what the message can still be edited with */
    std::optional<dpp::select_click_t> last_pick;
    std::optional<dpp::button_click_t> last_click;
    while (true) {
        auto result = co_await dpp::when_any{
            event.owner->co_sleep(5 * 60),
            event.owner->on_select_click.when([ids](const auto& pick) { return ids.has(pick.custom_id); }),
            event.owner->on_button_click.when([ids](const auto& click) { return ids.has(click.custom_id); })};
        if (result.index() == 0) {
            const dpp::interaction_create_t* latest = &event;
            if (last_pick) {
                latest = &*last_pick;
            } else if (last_click) {
                latest = &*last_click;
            }
            co_return co_await handle_reply(
                latest->co_edit_original_response(make_message(missed, page, without, std::nullopt)), ctx, nullptr,
                failure_counter);
        }

        if (result.index() == 1) {
            last_click.reset();
            last_pick.emplace(result.get<1>());
            without.clear();
            for (const auto& value : last_pick->values) {
                if (const auto series = magic_enum::enum_cast<ConcertSeries>(value)) {
                    without.insert(*series);
                }
            }
            missed = get_missed_songs(**attended, now, spoilers_ok, without);
            page = 0;
        } else {
            last_pick.reset();
            last_click.emplace(result.get<2>());
            if (last_click->custom_id == ids.next() && (page + 1) * step < missed.size()) {
                ++page;
            } else if (last_click->custom_id == ids.previous() && page > 0) {
                --page;
            }
        }

        const dpp::interaction_create_t& latest = last_pick ? static_cast<const dpp::interaction_create_t&>(*last_pick)
                                                            : *last_click;
        if (auto e = co_await handle_reply(latest.co_reply(dpp::ir_update_message, make_message(missed, page, without, ids)),
                                           ctx, nullptr, failure_counter); !e) {
            co_return e;
        }
    }
}

std::expected<dpp::interaction_response, std::error_code>
mymisses_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(std::make_error_code(std::errc::invalid_argument));
}

std::unique_ptr<iface_command>
make_mymisses_command(context& ctx)
{
    return std::make_unique<mymisses_command>(ctx);
}
