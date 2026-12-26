import std;
import boost.ut;
import async;
import db_worker;

namespace
{
    using namespace std::literals;

    struct environment
    {
        std::stop_token stop;
        std::stop_token query(async::get_stop_token_t) const noexcept { return stop; }
    };

    template <class T>
    struct tally
    {
        std::atomic<int> values = 0;
        std::atomic<int> errors = 0;
        std::atomic<int> stops = 0;
        std::optional<T> value;
        std::error_code error;
        std::thread::id completed_on;
        std::binary_semaphore done{0};

        int total() const { return values + errors + stops; }
    };

    template <class T>
    struct receiver
    {
        using receiver_concept = async::receiver_tag;

        tally<T>* t;
        std::stop_token stop;

        void set_value(T v) && noexcept { t->value = std::move(v); finish(t->values); }
        void set_error(std::error_code e) && noexcept { t->error = e; finish(t->errors); }
        void set_stopped() && noexcept { finish(t->stops); }
        environment get_env() const noexcept { return {stop}; }

        void finish(std::atomic<int>& channel) noexcept
        {
            t->completed_on = std::this_thread::get_id();
            ++channel;
            t->done.release();
        }
    };

    /* No get_env: the worker has to do without a stop token */
    struct plain_receiver
    {
        using receiver_concept = async::receiver_tag;

        std::atomic<int>* values;

        void set_value() && noexcept { ++*values; }
        void set_error(std::error_code) && noexcept {}
        void set_stopped() && noexcept {}
    };

    struct recorder : db_observer
    {
        std::mutex mutex;
        std::vector<db_report> reports;

        void on_finished(const db_report& r) noexcept override
        {
            std::scoped_lock lock{mutex};
            reports.push_back(r);
        }
    };
}

int main()
{
    using namespace boost::ut;

    "A value arrives once, from the database thread"_test = [] {
        db_worker worker;
        tally<std::string> t;
        std::thread::id ran_on;
        auto op = async::connect(worker.run("op", [&] {
            ran_on = std::this_thread::get_id();
            return "miku"s;
        }), receiver<std::string>{&t, {}});
        async::start(op);
        t.done.acquire();
        worker.close();
        expect(t.value == "miku"s);
        expect(eq(1, t.total()));
        expect(ran_on == t.completed_on);
        expect(ran_on != std::this_thread::get_id());
    };

    "Exceptions arrive as error codes"_test = [] {
        db_worker worker;
        tally<int> system;
        auto op1 = async::connect(worker.run("op", [] -> int {
            throw std::system_error(std::make_error_code(std::errc::no_space_on_device));
        }), receiver<int>{&system, {}});
        async::start(op1);

        tally<int> other;
        auto op2 = async::connect(worker.run("op", [] -> int { throw std::runtime_error("x"); }), receiver<int>{&other, {}});
        async::start(op2);

        worker.close();
        expect(system.error == std::errc::no_space_on_device);
        expect(other.error == std::errc::io_error);
        expect(eq(1, system.total()));
        expect(eq(1, other.total()));
    };

    "What is stopped in time never runs, and what has begun finishes"_test = [] {
        db_worker worker;
        std::stop_source stop;
        std::binary_semaphore began{0}, go_on{0};
        bool second_ran = false;

        tally<int> first;
        auto op1 = async::connect(worker.run("op", [&] {
            began.release();
            go_on.acquire();
            return 39;
        }), receiver<int>{&first, stop.get_token()});
        tally<int> second;
        auto op2 = async::connect(worker.run("op", [&] {
            second_ran = true;
            return 1;
        }), receiver<int>{&second, stop.get_token()});

        async::start(op1);
        began.acquire();
        async::start(op2);
        stop.request_stop();
        go_on.release();
        worker.close();

        expect(first.value == 39);
        expect(eq(1, first.total()));
        expect(not second_ran);
        expect(eq(1, second.stops.load()));
        expect(eq(1, second.total()));
    };

    "close() finishes what is queued and refuses the rest"_test = [] {
        db_worker worker;
        std::atomic<int> done = 0;
        std::binary_semaphore go_on{0};
        tally<int> blocker;
        auto op = async::connect(worker.run("op", [&] { go_on.acquire(); return 0; }), receiver<int>{&blocker, {}});
        async::start(op);
        auto count = [&] { return async::connect(worker.run("op", [] {}), plain_receiver{&done}); };
        /* Operation states can't move, so each is made in place */
        struct queued { decltype(count()) op; };
        std::vector<std::unique_ptr<queued>> ops;
        for (int i = 0; i < 10; ++i) {
            ops.emplace_back(new queued{count()});
            async::start(ops.back()->op);
        }
        go_on.release();
        worker.close();
        worker.close();
        expect(eq(10, done.load()));

        bool ran = false;
        tally<int> late;
        auto op2 = async::connect(worker.run("op", [&] { ran = true; return 1; }), receiver<int>{&late, {}});
        async::start(op2);
        expect(eq(1, late.stops.load()));
        expect(eq(1, late.total()));
        expect(not ran);
    };

    "Several threads can submit at once"_test = [] {
        constexpr int threads = 8, each = 500;
        db_worker worker;
        int count = 0; /* only the database thread touches it */
        std::atomic<int> bad = 0;
        {
            std::vector<std::jthread> submitters;
            for (int i = 0; i < threads; ++i) {
                submitters.emplace_back([&] {
                    for (int j = 0; j < each; ++j) {
                        tally<int> t;
                        auto op = async::connect(worker.run("op", [&] { return ++count; }), receiver<int>{&t, {}});
                        async::start(op);
                        t.done.acquire();
                        bad += t.total() != 1 || !t.value;
                    }
                });
            }
        }
        worker.close();
        expect(eq(threads * each, count));
        expect(eq(0, bad.load()));
    };

    "The observer sees every outcome"_test = [] {
        recorder seen;
        db_worker worker{&seen};
        tally<int> t[4];
        std::stop_source stop;
        stop.request_stop();
        auto a = async::connect(worker.run("a", [] { std::this_thread::sleep_for(5ms); return 1; }), receiver<int>{&t[0], {}});
        auto b = async::connect(worker.run("b", [] -> int {
            throw std::system_error(std::make_error_code(std::errc::io_error));
        }), receiver<int>{&t[1], {}});
        auto c = async::connect(worker.run("c", [] { return 1; }), receiver<int>{&t[2], stop.get_token()});
        auto d = async::connect(worker.run("d", [] { return 1; }), receiver<int>{&t[3], {}});
        async::start(a);
        async::start(b);
        async::start(c);
        worker.close();
        async::start(d);

        expect(fatal(eq(4UZ, seen.reports.size())));
        const auto& r = seen.reports;
        expect(r[0].op == "a"sv && r[0].outcome == db_outcome::value && r[0].ran >= 5ms && !r[0].error);
        expect(r[1].op == "b"sv && r[1].outcome == db_outcome::error && r[1].error == std::errc::io_error);
        expect(r[1].waited > 0ns);
        expect(r[2].op == "c"sv && r[2].outcome == db_outcome::stopped && r[2].ran == 0ns);
        expect(r[3].op == "d"sv && r[3].outcome == db_outcome::stopped && r[3].waited == 0ns);
    };

    "The oldest operation's age is there while a query hangs"_test = [] {
        db_worker worker;
        expect(worker.oldest_operation_age() == 0ns);
        std::binary_semaphore began{0}, go_on{0};
        tally<int> t;
        auto op = async::connect(worker.run("op", [&] { began.release(); go_on.acquire(); return 1; }), receiver<int>{&t, {}});
        async::start(op);
        began.acquire();
        std::this_thread::sleep_for(20ms);
        expect(worker.oldest_operation_age() >= 20ms);
        go_on.release();
        worker.close();
        expect(worker.oldest_operation_age() == 0ns);
    };
}
