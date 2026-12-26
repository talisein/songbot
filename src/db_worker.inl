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
/* The contents of the module db_worker. A file of its own, without includes,
 * imports or exports, so that test/db_worker_stdexec.cpp can compile it against
 * stdexec's names instead of those in async.cppm. stdexec itself cannot be
 * wrapped in a module: GCC 16 rejects its TU-local lambdas. */

enum class db_outcome
{
    value,
    error,
    stopped,
};

/* An operation that is about to complete */
struct db_report
{
    std::string_view op;
    db_outcome outcome;
    std::error_code error;
    /* In the queue, and in the query itself. Zero if it never got there. */
    std::chrono::steady_clock::duration waited;
    std::chrono::steady_clock::duration ran;
};

/* For metrics. Called on the database thread, or, for an operation that comes
 * after close(), on the thread that started it. */
class db_observer
{
public:
    virtual ~db_observer() = default;
    virtual void on_finished(const db_report& report) noexcept = 0;
};

/* Runs functions one at a time, in order, on its own thread.
 *
 * run() returns a sender (see async.cppm) that completes with one of:
 *   - set_value: what the function returned
 *   - set_error: the std::error_code of the std::system_error it threw, or
 *     std::errc::io_error for any other exception
 *   - set_stopped: it never ran, because its receiver's stop token asked for
 *     that in time or because the worker is closed
 * A function that has begun always finishes.
 *
 * Receivers are completed on the database thread, so they must hand anything
 * that takes time to another one. */
class db_worker
{
    using clock = std::chrono::steady_clock;

    /* The queue links the operation states themselves, so queueing allocates
     * nothing. A completed operation may be gone: don't touch it again. */
    struct node
    {
        node* next = nullptr;
        void (*execute)(node*) noexcept = nullptr;
        clock::time_point submitted{};
    };

    template <class Fn, class Receiver>
    class operation : node
    {
        friend class db_worker;

        using result = std::invoke_result_t<Fn>;

        db_worker* worker;
        std::string_view name;
        Fn fn;
        Receiver receiver;

        std::expected<result, std::error_code> invoke() noexcept
        {
            try {
                if constexpr (std::is_void_v<result>) {
                    std::invoke(std::move(fn));
                    return {};
                } else {
                    return std::invoke(std::move(fn));
                }
            } catch (const std::system_error& e) {
                return std::unexpected(e.code());
            } catch (...) {
                return std::unexpected(std::make_error_code(std::errc::io_error));
            }
        }

        void stop(clock::duration waited) noexcept
        {
            worker->report({name, db_outcome::stopped, {}, waited, {}});
            async::set_stopped(std::move(receiver));
        }

        void run() noexcept
        {
            const auto began = clock::now();
            const auto waited = began - this->submitted;
            if (async::get_stop_token(async::get_env(receiver)).stop_requested()) {
                stop(waited);
                return;
            }
            auto res = invoke();
            const auto ran = clock::now() - began;
            if (!res) {
                worker->report({name, db_outcome::error, res.error(), waited, ran});
                async::set_error(std::move(receiver), std::move(res).error());
                return;
            }
            worker->report({name, db_outcome::value, {}, waited, ran});
            if constexpr (std::is_void_v<result>) {
                async::set_value(std::move(receiver));
            } else {
                async::set_value(std::move(receiver), *std::move(res));
            }
        }

    public:
        using operation_state_concept = async::operation_state_tag;

        operation(db_worker* worker, std::string_view name, Fn fn, Receiver receiver) :
            worker(worker), name(name), fn(std::move(fn)), receiver(std::move(receiver))
        {
            this->execute = [](node* n) noexcept { static_cast<operation*>(n)->run(); };
        }

        operation(operation&&) = delete;

        void start() & noexcept
        {
            if (!worker->push(this)) {
                stop({});
            }
        }
    };

    template <class Fn>
    class run_sender
    {
        using result = std::invoke_result_t<Fn>;
        static_assert(std::is_void_v<result> || std::is_nothrow_move_constructible_v<result>);

        db_worker* worker;
        std::string_view name;
        Fn fn;

    public:
        using sender_concept = async::sender_tag;

        run_sender(db_worker* worker, std::string_view name, Fn fn) :
            worker(worker), name(name), fn(std::move(fn))
        {
        }

        template <class Self, class... Env>
        static consteval auto get_completion_signatures()
        {
            if constexpr (std::is_void_v<result>) {
                return async::completion_signatures<
                    async::set_value_t(), async::set_error_t(std::error_code), async::set_stopped_t()>{};
            } else {
                return async::completion_signatures<
                    async::set_value_t(result), async::set_error_t(std::error_code), async::set_stopped_t()>{};
            }
        }

        template <class Receiver>
        operation<Fn, Receiver> connect(Receiver receiver) &&
        {
            return {worker, name, std::move(fn), std::move(receiver)};
        }
    };

    bool push(node* n) noexcept
    {
        std::scoped_lock lock{mutex};
        if (closed) {
            return false;
        }
        n->submitted = clock::now();
        (tail ? tail->next : head) = n;
        tail = n;
        /* Under the lock: once it is released, close() may return and the
         * worker be destroyed */
        wakeup.notify_one();
        return true;
    }

    void loop() noexcept
    {
        std::unique_lock lock{mutex};
        while (true) {
            wakeup.wait(lock, [this] { return head || closed; });
            if (!head) {
                return;
            }
            node* n = std::exchange(head, head->next);
            if (!head) {
                tail = nullptr;
            }
            running_since = n->submitted;
            /* Never held while a query runs: oldest_operation_age() has to
             * answer when one hangs */
            lock.unlock();
            n->execute(n);
            lock.lock();
            running_since.reset();
        }
    }

    void report(const db_report& r) const noexcept
    {
        if (observer) {
            observer->on_finished(r);
        }
    }

    db_observer* const observer;
    mutable std::mutex mutex;
    std::condition_variable wakeup;
    node* head = nullptr;
    node* tail = nullptr;
    /* When the operation being run was submitted */
    std::optional<clock::time_point> running_since;
    bool closed = false;
    std::once_flag joined;
    /* Last, because it uses everything above */
    std::thread thread;

public:
    /* The observer, if any, must outlive the worker */
    explicit db_worker(db_observer* observer = nullptr) :
        observer(observer), thread([this] { loop(); })
    {
    }

    ~db_worker() { close(); }

    db_worker(db_worker&&) = delete;

    /* The name is for the observer and is not copied: pass a literal */
    template <class Fn>
    run_sender<Fn> run(std::string_view name, Fn fn)
    {
        return {this, name, std::move(fn)};
    }

    /* Finishes what is queued, then stops the thread. Later operations complete
     * as stopped. Can be called more than once, but not from the database
     * thread. */
    void close()
    {
        {
            std::scoped_lock lock{mutex};
            closed = true;
            wakeup.notify_one();
        }
        std::call_once(joined, [this] { thread.join(); });
    }

    /* How long ago the oldest unfinished operation was submitted; zero if there
     * is none. Grows without end if a query hangs. Does not wait for one. */
    std::chrono::steady_clock::duration oldest_operation_age() const
    {
        std::scoped_lock lock{mutex};
        if (running_since) {
            return clock::now() - *running_since;
        }
        return head ? clock::now() - head->submitted : clock::duration::zero();
    }
};
