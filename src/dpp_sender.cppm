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
/* Awaiting a sender (see async.cppm) in a D++ coroutine */
export module dpp_sender;

import std;
import dpp;
import async;

namespace dpp_sender
{
    template <class... Ts>
    struct types {};

    template <class Signature>
    struct completion;

    template <class... Vs>
    struct completion<async::set_value_t(Vs...)>
    {
        using values = types<types<Vs...>>;
        static constexpr bool error_ok = true;
    };

    template <class E>
    struct completion<async::set_error_t(E)>
    {
        using values = types<>;
        static constexpr bool error_ok = std::same_as<E, std::error_code>;
    };

    template <>
    struct completion<async::set_stopped_t()>
    {
        using values = types<>;
        static constexpr bool error_ok = true;
    };

    template <class... Lists>
    struct concat { using type = types<>; };

    template <class... As, class... Bs, class... Rest>
    struct concat<types<As...>, types<Bs...>, Rest...> : concat<types<As..., Bs...>, Rest...> {};

    template <class... As>
    struct concat<types<As...>> { using type = types<As...>; };

    /* Only defined for a single way to succeed, with at most one value */
    template <class Values>
    struct single;

    template <>
    struct single<types<types<>>> { using type = void; };

    template <class T>
    struct single<types<types<T>>> { using type = T; };

    template <class Signatures>
    struct result;

    template <class... Signatures>
        requires (completion<Signatures>::error_ok && ...)
    struct result<async::completion_signatures<Signatures...>> :
        single<typename concat<typename completion<Signatures>::values...>::type> {};

    struct environment
    {
        std::stop_token stop;

        std::stop_token query(async::get_stop_token_t) const noexcept { return stop; }
    };

    template <class Sender>
    using result_t = result<async::completion_signatures_of_t<Sender, environment>>::type;
}

/* Runs a function later, on another thread. For the bot that is
 * dpp::cluster::queue_work. */
export using resume_fn = std::function<void(std::function<void()>)>;

/* A sender that as_task can await: it succeeds with one value or none, and its
 * errors are std::error_code */
export template <class Sender>
concept task_sender = requires { typename dpp_sender::result_t<Sender>; };

namespace dpp_sender
{
    template <class Sender>
    class awaiter
    {
        using value_type = result_t<Sender>;
        using stored_type = std::conditional_t<std::is_void_v<value_type>, std::monostate, value_type>;

        struct pending {};
        struct stopped {};

        struct receiver
        {
            using receiver_concept = async::receiver_tag;

            awaiter* self;

            template <class... Values>
            void set_value(Values&&... values) && noexcept
            {
                self->outcome.template emplace<1>(std::forward<Values>(values)...);
                self->finish();
            }

            void set_error(std::error_code e) && noexcept
            {
                self->outcome.template emplace<2>(e);
                self->finish();
            }

            void set_stopped() && noexcept
            {
                self->outcome.template emplace<3>();
                self->finish();
            }

            environment get_env() const noexcept { return {self->stop}; }
        };

        const resume_fn& resume;
        std::stop_token stop;
        std::coroutine_handle<> waiting;
        std::variant<pending, stored_type, std::error_code, stopped> outcome;
        async::connect_result_t<Sender, receiver> operation;

        /* The coroutine may already be running again, and this awaiter gone,
         * before resume() returns */
        void finish() noexcept
        {
            resume([handle = waiting] { handle.resume(); });
        }

    public:
        awaiter(Sender&& sender, const resume_fn& resume, std::stop_token stop) :
            resume(resume), stop(std::move(stop)), operation(async::connect(std::move(sender), receiver{this}))
        {
        }

        awaiter(awaiter&&) = delete;

        bool await_ready() const noexcept { return false; }

        void await_suspend(std::coroutine_handle<> handle) noexcept
        {
            waiting = handle;
            async::start(operation);
        }

        std::expected<value_type, std::error_code> await_resume()
        {
            if (std::holds_alternative<stopped>(outcome)) {
                throw dpp::task_cancelled_exception("the operation was stopped");
            }
            if (outcome.index() == 2) {
                return std::unexpected(std::get<2>(outcome));
            }
            if constexpr (std::is_void_v<value_type>) {
                return {};
            } else {
                return std::get<1>(std::move(outcome));
            }
        }
    };
}

/* Starts the sender at once. The coroutine that awaits the task continues where
 * resume puts it, not on the thread that completed the sender.
 *
 * An operation that was stopped throws dpp::task_cancelled_exception from
 * co_await, so that it can't be taken for a failed one. Dropping the task
 * discards the result, but doesn't stop the operation: that takes the token. */
export template <task_sender Sender>
dpp::task<std::expected<dpp_sender::result_t<Sender>, std::error_code>>
as_task(Sender sender, resume_fn resume, std::stop_token stop = {})
{
    co_return co_await dpp_sender::awaiter<Sender>(std::move(sender), resume, std::move(stop));
}
