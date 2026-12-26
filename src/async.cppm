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
/* The names from std::execution (C++26) that songbot uses, until libstdc++ has
 * them. Same spelling and rules, so that adopting the standard's means replacing
 * this namespace's contents with using-declarations: get_stop_token comes from
 * std, the rest from std::execution.
 *
 * In short: connect(sender, receiver) makes an operation state, which must stay
 * where it is; start() starts it; it then completes exactly once, by calling
 * set_value, set_error or set_stopped on the receiver. That call may destroy the
 * operation state. */
export module async;

import std;

export namespace async
{
    struct sender_tag {};
    struct receiver_tag {};
    struct operation_state_tag {};

    /* Completions take the receiver as an rvalue and must not throw */
    struct set_value_t
    {
        template <class Receiver, class... Values>
            requires (!std::is_lvalue_reference_v<Receiver>) &&
                requires(Receiver&& r, Values&&... vs) {
                    { std::forward<Receiver>(r).set_value(std::forward<Values>(vs)...) } noexcept;
                }
        void operator()(Receiver&& r, Values&&... vs) const noexcept
        {
            std::forward<Receiver>(r).set_value(std::forward<Values>(vs)...);
        }
    };

    struct set_error_t
    {
        template <class Receiver, class Error>
            requires (!std::is_lvalue_reference_v<Receiver>) &&
                requires(Receiver&& r, Error&& e) {
                    { std::forward<Receiver>(r).set_error(std::forward<Error>(e)) } noexcept;
                }
        void operator()(Receiver&& r, Error&& e) const noexcept
        {
            std::forward<Receiver>(r).set_error(std::forward<Error>(e));
        }
    };

    struct set_stopped_t
    {
        template <class Receiver>
            requires (!std::is_lvalue_reference_v<Receiver>) &&
                requires(Receiver&& r) {
                    { std::forward<Receiver>(r).set_stopped() } noexcept;
                }
        void operator()(Receiver&& r) const noexcept
        {
            std::forward<Receiver>(r).set_stopped();
        }
    };

    struct connect_t
    {
        template <class Sender, class Receiver>
            requires requires(Sender&& s, Receiver&& r) {
                std::forward<Sender>(s).connect(std::forward<Receiver>(r));
            }
        auto operator()(Sender&& s, Receiver&& r) const
        {
            return std::forward<Sender>(s).connect(std::forward<Receiver>(r));
        }
    };

    struct start_t
    {
        template <class Operation>
            requires requires(Operation& op) {
                { op.start() } noexcept;
            }
        void operator()(Operation& op) const noexcept
        {
            op.start();
        }
    };

    /* What a receiver without get_env has: no answers to any query */
    template <class...>
    struct env {};

    struct get_env_t
    {
        template <class T>
        auto operator()(const T& t) const noexcept
        {
            if constexpr (requires { t.get_env(); }) {
                static_assert(noexcept(t.get_env()));
                return t.get_env();
            } else {
                return env<>{};
            }
        }
    };

    /* What an environment without a stop token has */
    struct never_stop_token
    {
        static constexpr bool stop_requested() noexcept { return false; }
        static constexpr bool stop_possible() noexcept { return false; }
        bool operator==(const never_stop_token&) const = default;
    };

    struct get_stop_token_t
    {
        template <class Env>
        auto operator()(const Env& e) const noexcept
        {
            if constexpr (requires { e.query(*this); }) {
                static_assert(noexcept(e.query(*this)));
                return e.query(*this);
            } else {
                return never_stop_token{};
            }
        }
    };

    inline constexpr set_value_t set_value{};
    inline constexpr set_error_t set_error{};
    inline constexpr set_stopped_t set_stopped{};
    inline constexpr connect_t connect{};
    inline constexpr start_t start{};
    inline constexpr get_env_t get_env{};
    inline constexpr get_stop_token_t get_stop_token{};

    /* How a sender may complete: set_value_t(int), set_error_t(std::error_code), ... */
    template <class... Signatures>
    struct completion_signatures {};

    template <class Sender, class... Env>
    using completion_signatures_of_t =
        decltype(std::remove_cvref_t<Sender>::template get_completion_signatures<Sender, Env...>());

    template <class Receiver>
    using env_of_t = decltype(get_env(std::declval<Receiver>()));

    template <class Sender, class Receiver>
    using connect_result_t = decltype(connect(std::declval<Sender>(), std::declval<Receiver>()));
}
