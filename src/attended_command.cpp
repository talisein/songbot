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
import :factories;
import bot;
import concerts;
import dpp;
import prometheus;
import settings;
import songbot.errors;

namespace
{
    using namespace std::literals;

    /* As many as a select menu of Discord's can have */
    constexpr std::size_t max_options = 25;

    /* A message can have 4000 characters. The rest is for the text around the
     * list. */
    constexpr std::size_t max_list_size = 3000;

    constexpr std::string_view footer =
        "-# Only you see this. [What I store about you](https://mikutime.link/bot/privacy/), and `/erase-my-data` deletes it.";

    /* The shows that a user attended: first the tour, then which of its shows */
    class attended_command : public iface_command
    {
    public:
        explicit attended_command(context& ctx) noexcept;

        dpp::slashcommand get_command() override;
        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
        prometheus::Counter* ac_success_counter;
        prometheus::Counter* ac_no_match_counter;
        prometheus::Counter* ac_failure_counter;
    };

    using show_keys = std::set<std::string>;

    std::chrono::sys_seconds
    now_in_seconds()
    {
        return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    }

    /* An online show counts once, as its first airing. Others may be stored from when
     * each was a show of its own. */
    show_keys
    merge_airings(const show_keys& stored)
    {
        show_keys merged;
        for (const auto& key : stored) {
            const auto show = lookup_show(key);
            merged.insert(show ? show_key(get_airings(*show).front()) : key);
        }
        return merged;
    }

    std::string
    count_shows(std::size_t n)
    {
        return std::format("{} {}", n, n == 1 ? "show" : "shows");
    }

    dpp::component
    text(std::string content)
    {
        return dpp::component().set_type(dpp::cot_text_display).set_content(std::move(content));
    }

    dpp::component
    in_row(const dpp::component& component)
    {
        return dpp::component().set_type(dpp::cot_action_row).add_component_v2(component);
    }

    dpp::component
    button(std::string_view label, const std::string& id)
    {
        return dpp::component().set_type(dpp::cot_button).set_style(dpp::cos_secondary).set_label(label).set_id(id);
    }

    dpp::message
    empty_message()
    {
        return dpp::message().set_flags(dpp::message_flags::m_using_components_v2 | dpp::message_flags::m_ephemeral);
    }

    /* The IDs of the components of one message. All start with the same key, so
     * that the clicks on it can be told from those on others. */
    struct component_ids
    {
        std::string key;

        std::string tours() const { return key + ":tours"; }
        std::string previous() const { return key + ":previous"; }
        std::string next() const { return key + ":next"; }
        std::string list() const { return key + ":list"; }
        std::string add() const { return key + ":add"; }
        std::string all_tours(std::size_t menu) const { return std::format("{}:all{}", key, menu); }
        std::string shows(std::size_t menu) const { return std::format("{}:shows{}", key, menu); }

        bool has(std::string_view id) const { return id.starts_with(key + ":"); }
    };

    struct attended_tour
    {
        ConcertTour tour;
        std::size_t count;
        std::string line;
    };

    struct attended_list
    {
        /* The latest first */
        std::vector<attended_tour> tours;
        std::size_t shows = 0;
        /* Keys that no show has (any more) */
        std::size_t unknown = 0;
    };

    attended_list
    make_list(const show_keys& attended)
    {
        attended_list list;
        std::map<ConcertTour, std::vector<live_event>> by_tour;
        for (const auto& key : attended) {
            if (auto show = lookup_show(key)) {
                by_tour[show->tour].push_back(std::move(*show));
                ++list.shows;
            } else {
                ++list.unknown;
            }
        }

        const auto starts = [](const live_event& show) { return show.start_time.get_sys_time(); };
        std::vector<std::pair<std::chrono::sys_seconds, attended_tour>> tours;
        for (auto& [tour, shows] : by_tour) {
            std::ranges::sort(shows, {}, starts);
            const auto label = tour_label(tour);
            std::string names;
            for (const auto& show : shows) {
                const auto name = show_name(show);
                if (name != label) {
                    names += std::format("{}{}", names.empty() ? "" : ", ", name);
                }
            }
            auto line = names.empty() ? std::format("**{}**\n", label) : std::format("**{}**: {}\n", label, names);
            tours.emplace_back(starts(shows.back()), attended_tour{tour, shows.size(), std::move(line)});
        }
        std::ranges::sort(tours, std::greater{}, [](const auto& t) { return t.first; });
        list.tours = tours | std::views::values | std::ranges::to<std::vector>();
        return list;
    }

    /* As many tours a page as fit in its text and its menu. At least one page. */
    std::vector<std::span<const attended_tour>>
    make_pages(std::span<const attended_tour> tours)
    {
        std::vector<std::span<const attended_tour>> pages;
        while (!tours.empty()) {
            std::size_t n = 0, size = 0;
            while (n < tours.size() && n < max_options && (n == 0 || size + tours[n].line.size() <= max_list_size)) {
                size += tours[n++].line.size();
            }
            pages.push_back(tours.first(n));
            tours = tours.subspan(n);
        }
        if (pages.empty()) {
            pages.emplace_back();
        }
        return pages;
    }

    /* Without IDs, there is nothing to click. Puts the page in range. */
    dpp::message
    list_message(const show_keys& attended, std::size_t& page, const std::optional<component_ids>& ids)
    {
        const auto list = make_list(attended);
        const auto pages = make_pages(list.tours);
        page = std::min(page, pages.size() - 1);

        std::string content = "## Shows you attended\n";
        if (list.tours.empty()) {
            content += "None that I know of. Record some with `/attended` and a tour, for example `/attended tour:Miku Expo 2025`. "
                       "You can also search for a city.\n";
        } else {
            content += std::format("{} of {} {}", count_shows(list.shows), list.tours.size(),
                                   list.tours.size() == 1 ? "tour" : "tours");
            if (pages.size() > 1) {
                content += std::format(", page {} of {}", page + 1, pages.size());
            }
            content += "\n\n";
            for (const auto& tour : pages[page]) {
                content += tour.line;
            }
        }
        if (list.unknown) {
            content += std::format("\n-# And {} that I can't find any more. My data must have changed; I have kept your record.\n",
                                   count_shows(list.unknown));
        }

        auto message = empty_message();
        message.add_component_v2(text(std::move(content)));
        if (ids && !list.tours.empty()) {
            auto menu = dpp::component().set_type(dpp::cot_selectmenu).set_id(ids->tours()).set_placeholder("Change a tour");
            for (const auto& tour : pages[page]) {
                menu.add_select_option(dpp::select_option(tour_label(tour.tour), tour_to_string(tour.tour), count_shows(tour.count)));
            }
            message.add_component_v2(in_row(menu));
            if (pages.size() > 1) {
                auto buttons = dpp::component().set_type(dpp::cot_action_row);
                buttons.add_component_v2(button("Previous", ids->previous()).set_disabled(page == 0));
                buttons.add_component_v2(button("Next", ids->next()).set_disabled(page + 1 == pages.size()));
                message.add_component_v2(buttons);
            }
        }
        if (ids) {
            message.add_component_v2(in_row(button("Add a tour", ids->add())));
        }
        message.add_component_v2(text(std::string(footer)));
        return message;
    }

    /* Every tour that has begun, the latest first, in as many menus as it takes */
    dpp::message
    all_tours_message(const show_keys& attended, const component_ids& ids)
    {
        const auto now = now_in_seconds();
        std::map<ConcertTour, std::size_t> recorded;
        for (const auto& tour : make_list(attended).tours) {
            recorded[tour.tour] = tour.count;
        }

        auto message = empty_message();
        message.add_component_v2(text("## Add a tour\nPick one to see its shows."));
        const auto tours = match_tours("", now);
        for (const auto& [i, some] : std::views::enumerate(tours | std::views::chunk(max_options))) {
            const auto year = [now](ConcertTour tour) {
                return std::format("{:%Y}", get_started_shows(tour, now).back().start_time.get_local_time());
            };
            const auto from = year(some.back()), to = year(some.front());
            auto menu = dpp::component()
                .set_type(dpp::cot_selectmenu)
                .set_id(ids.all_tours(static_cast<std::size_t>(i)))
                .set_placeholder(from == to ? from : std::format("{} to {}", from, to));
            for (const auto tour : some) {
                auto description = year(tour);
                if (const auto it = recorded.find(tour); it != recorded.end()) {
                    description += std::format(", you attended {}", count_shows(it->second));
                }
                menu.add_select_option(dpp::select_option(tour_label(tour), tour_to_string(tour), description));
            }
            message.add_component_v2(in_row(menu));
        }
        message.add_component_v2(in_row(button("My list", ids.list())));
        message.add_component_v2(text(std::string(footer)));
        return message;
    }

    /* The shows that have started, a menu at a time */
    std::vector<std::vector<live_event>>
    make_menus(ConcertTour tour)
    {
        return get_started_shows(tour, now_in_seconds()) | std::views::chunk(max_options) |
            std::ranges::to<std::vector<std::vector<live_event>>>();
    }

    dpp::message
    tour_message(ConcertTour tour, const show_keys& attended, const std::optional<component_ids>& ids, std::string_view note)
    {
        const auto menus = make_menus(tour);
        std::size_t recorded = 0;
        for (const auto& show : menus | std::views::join) {
            recorded += attended.contains(show_key(show));
        }

        auto message = empty_message();
        message.add_component_v2(text(std::format(
            "## {}\n{}", tour_label(tour),
            ids ? "Pick the shows you attended. Changes are saved when you close the menu."s
                : std::format("You attended {}.", recorded ? count_shows(recorded) : "none of its shows that I know of"s))));
        if (ids) {
            for (const auto& [i, shows] : std::views::enumerate(menus)) {
                auto menu = dpp::component()
                    .set_type(dpp::cot_selectmenu)
                    .set_id(ids->shows(static_cast<std::size_t>(i)))
                    .set_placeholder("No shows")
                    .set_min_values(0)
                    .set_max_values(static_cast<std::uint32_t>(shows.size()));
                for (const auto& show : shows) {
                    const auto key = show_key(show);
                    menu.add_select_option(
                        dpp::select_option(show_name(show), key,
                                           std::format("{:%F}, {}", show.start_time.get_local_time(), show.location_name))
                            .set_default(attended.contains(key)));
                }
                message.add_component_v2(in_row(menu));
            }
            message.add_component_v2(dpp::component()
                                         .set_type(dpp::cot_action_row)
                                         .add_component_v2(button("Add another tour", ids->add()))
                                         .add_component_v2(button("My list", ids->list())));
        }
        if (!note.empty()) {
            message.add_component_v2(text(std::string(note)));
        }
        message.add_component_v2(text(std::string(footer)));
        return message;
    }

    /* What the user typed or picked, or why it can't be used */
    std::expected<ConcertTour, std::string>
    find_tour(const std::string& typed)
    {
        auto tour = tour_from_string(typed);
        if (!tour) {
            const auto matches = match_tours(typed, now_in_seconds());
            if (matches.empty()) {
                return std::unexpected("I'm sorry, I don't know a past tour like that. Try its name, its year or a city.");
            }
            if (matches.size() > 1) {
                return std::unexpected(std::format("That could be any of {} tours. Please pick one of the suggestions that "
                                                   "appear while you type.", matches.size()));
            }
            tour = matches.front();
        }
        if (get_started_shows(*tour, now_in_seconds()).empty()) {
            const auto shows = get_shows(*tour);
            if (shows.empty()) {
                return std::unexpected("I'm sorry, I don't know the shows of that tour.");
            }
            return std::unexpected(std::format("{} hasn't begun. Its first show is on <t:{}:D>.", tour_label(*tour),
                                               shows.front().start_time.get_sys_time().time_since_epoch().count()));
        }
        return *tour;
    }
}

attended_command::attended_command(context& ctx) noexcept :
    iface_command(ctx, "attended", "The concerts you attended: see your list, or pick a tour to add its shows")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "attended"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "attended"}, {"result", "failure"}});
    ac_success_counter = &ctx.autocompletion_counter->Add({{"event", "attended"}, {"result", "success"}});
    ac_no_match_counter = &ctx.autocompletion_counter->Add({{"event", "attended"}, {"result", "no-match"}});
    ac_failure_counter = &ctx.autocompletion_counter->Add({{"event", "attended"}, {"result", "failure"}});
}

dpp::slashcommand
attended_command::get_command()
{
    auto cmd = iface_command::get_command();
    auto opt = dpp::command_option(dpp::command_option_type::co_string, "tour",
                                   "Tour, year or city, e.g. Seoul 2025. Leave it out to see your list", false);
    opt.set_auto_complete(true);
    cmd.add_option(std::move(opt));
    return cmd;
}

/* Nothing here logs who it is about, or which shows: the privacy policy says so */
dpp::task<std::expected<void, std::error_code>>
attended_command::on_slashcommand(const dpp::slashcommand_t event)
{
    /* The tour whose shows are on display. Without one, it is the list, or all tours
     * if the user is adding one. */
    std::optional<ConcertTour> tour;
    bool adding = false;
    std::string refusal;
    if (!ctx->has_settings()) {
        refusal = "I'm sorry, I can't store anything right now.";
    } else if (const auto param = event.get_parameter("tour"); std::holds_alternative<std::string>(param)) {
        if (auto found = find_tour(std::get<std::string>(param))) {
            tour = *found;
        } else {
            refusal = std::move(found.error());
        }
    }
    if (!refusal.empty()) {
        const auto msg = dpp::message(refusal).set_flags(dpp::message_flags::m_ephemeral);
        co_return co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
    }

    const auto user_id = event.command.usr.id;
    auto stored = co_await ctx->store->co_attended(user_id);
    if (!stored) {
        const auto msg = dpp::message("I'm sorry, I couldn't read your list.").set_flags(dpp::message_flags::m_ephemeral);
        co_await handle_reply(event.co_reply(msg), ctx, nullptr, failure_counter);
        co_return std::unexpected(stored.error());
    }
    show_keys attended = merge_airings(*stored);

    const component_ids ids{ctx->keygen()};
    std::size_t page = 0;
    std::string note;
    const auto render = [&](const std::optional<component_ids>& with_ids) {
        if (adding && with_ids) {
            return all_tours_message(attended, *with_ids);
        }
        return tour ? tour_message(*tour, attended, with_ids, note) : list_message(attended, page, with_ids);
    };
    if (auto e = co_await handle_reply(event.co_reply(render(ids)), ctx, success_counter, failure_counter); !e) {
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
        note.clear();
        if (result.index() == 0) {
            const dpp::interaction_create_t* latest = &event;
            if (last_pick) {
                latest = &*last_pick;
            } else if (last_click) {
                latest = &*last_click;
            }
            co_return co_await handle_reply(latest->co_edit_original_response(render(std::nullopt)), ctx, nullptr,
                                            failure_counter);
        }

        if (result.index() == 1) {
            last_click.reset();
            last_pick.emplace(result.get<1>());
            if (adding || last_pick->custom_id == ids.tours()) {
                adding = false;
                if (!last_pick->values.empty()) {
                    tour = tour_from_string(last_pick->values.front());
                }
            } else if (tour) {
                /* Only the shows of this menu change: not those of the other, nor
                 * keys that no show has */
                show_keys present;
                std::vector<std::string> absent;
                std::size_t added = 0, removed = 0;
                for (const auto& [i, shows] : std::views::enumerate(make_menus(*tour))) {
                    if (last_pick->custom_id != ids.shows(static_cast<std::size_t>(i))) {
                        continue;
                    }
                    for (const auto& show : shows) {
                        /* Later airings go, picked or not: the first stands for them */
                        for (const auto& airing : get_airings(show) | std::views::drop(1)) {
                            absent.push_back(show_key(airing));
                        }
                        auto key = show_key(show);
                        if (std::ranges::contains(last_pick->values, key)) {
                            added += !attended.contains(key);
                            present.insert(std::move(key));
                        } else {
                            removed += attended.contains(key);
                            absent.push_back(std::move(key));
                        }
                    }
                }
                const auto saved = co_await ctx->store->co_set_attended(user_id, present, absent);
                if (saved) {
                    note = added || removed
                        ? std::format("Saved: {} added, {} removed.", added, removed) : "Nothing changed."s;
                    for (const auto& key : absent) {
                        attended.erase(key);
                    }
                    attended.merge(present);
                } else {
                    note = "I'm sorry, I couldn't save that. Nothing has changed.";
                    failure_counter->Increment();
                    ctx->log_error("/{}: couldn't save: {}", cmd_name, saved.error().message());
                }
            }
        } else {
            last_pick.reset();
            last_click.emplace(result.get<2>());
            adding = last_click->custom_id == ids.add();
            if (adding || last_click->custom_id == ids.list()) {
                tour.reset();
            } else if (last_click->custom_id == ids.next()) {
                ++page;
            } else if (last_click->custom_id == ids.previous() && page > 0) {
                --page;
            }
        }

        const dpp::interaction_create_t& latest = last_pick ? static_cast<const dpp::interaction_create_t&>(*last_pick)
                                                            : *last_click;
        if (auto e = co_await handle_reply(latest.co_reply(dpp::ir_update_message, render(ids)), ctx, nullptr,
                                           failure_counter); !e) {
            co_return e;
        }
    }
}

std::expected<dpp::interaction_response, std::error_code>
attended_command::on_autocomplete(const dpp::autocomplete_t& event)
{
    const auto it = std::ranges::find_if(event.options, &dpp::command_option::focused);
    if (it == event.options.end() || !std::holds_alternative<std::string>(it->value)) {
        ac_failure_counter->Increment();
        return std::unexpected(songbot_error::autocomplete_no_focused_option);
    }
    const auto matches = match_tours(std::get<std::string>(it->value), now_in_seconds());
    if (matches.empty()) {
        ac_no_match_counter->Increment();
        return std::unexpected(songbot_error::autocomplete_no_match);
    }
    auto response = dpp::interaction_response(dpp::ir_autocomplete_reply);
    for (const auto tour : matches | std::views::take(AUTOCOMPLETE_MAX_CHOICES)) {
        response.add_autocomplete_choice(dpp::command_option_choice(tour_label(tour), std::string(tour_to_string(tour))));
    }
    ac_success_counter->Increment();
    return response;
}

std::unique_ptr<iface_command>
make_attended_command(context& ctx)
{
    return std::make_unique<attended_command>(ctx);
}
