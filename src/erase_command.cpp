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
import dpp;
import prometheus;
import songbot.errors;

namespace
{
    /* Not written yet. Registered already, because Discord's clients can take a
     * while to notice a new command. */
    class erase_command : public iface_command
    {
    public:
        explicit erase_command(context& ctx) noexcept;

        dpp::task<std::expected<void, std::error_code>> on_slashcommand(const dpp::slashcommand_t event) override;
        std::expected<dpp::interaction_response, std::error_code> on_autocomplete(const dpp::autocomplete_t& event) override;

    private:
        prometheus::Counter* success_counter;
        prometheus::Counter* failure_counter;
    };
}

erase_command::erase_command(context& ctx) noexcept :
    iface_command(ctx, "erase-my-data", "Delete what I store about you. I will ask before I do it")
{
    success_counter = &ctx.slashcommand_counter->Add({{"command", "erase-my-data"}, {"result", "success"}});
    failure_counter = &ctx.slashcommand_counter->Add({{"command", "erase-my-data"}, {"result", "failure"}});
}

dpp::task<std::expected<void, std::error_code>>
erase_command::on_slashcommand(const dpp::slashcommand_t event)
{
    const auto msg = dpp::message("This command isn't ready yet. Please try again in a few days.")
        .set_flags(dpp::message_flags::m_ephemeral);
    co_return co_await handle_reply(event.co_reply(msg), ctx, success_counter, failure_counter);
}

std::expected<dpp::interaction_response, std::error_code>
erase_command::on_autocomplete(const dpp::autocomplete_t&)
{
    return std::unexpected(songbot_error::autocomplete_no_match);
}

std::unique_ptr<iface_command>
make_erase_command(context& ctx)
{
    return std::make_unique<erase_command>(ctx);
}
