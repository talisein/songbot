import std;
import boost.ut;
import dpp;
import async;
import db_worker;
import dpp_sender;
import settings;
import songbot.errors;
import temp_dir;

namespace
{
    using namespace std::literals;

    using settings_map = std::map<std::string, std::string>;

    /* boost.ut would try to print the maps, and can't */
    bool same(const settings_map& a, const settings_map& b) { return a == b; }

    /* In place of D++'s thread pool */
    class executor
    {
        std::mutex mutex;
        std::condition_variable_any changed;
        std::deque<std::function<void()>> queue;
        std::jthread thread{[this](std::stop_token stop) {
            std::unique_lock lock{mutex};
            while (changed.wait(lock, stop, [this] { return !queue.empty(); })) {
                auto next = std::move(queue.front());
                queue.pop_front();
                lock.unlock();
                next();
                next = nullptr;
                lock.lock();
            }
        }};

    public:
        resume_fn resume()
        {
            return [this](std::function<void()> fn) {
                std::scoped_lock lock{mutex};
                queue.push_back(std::move(fn));
                changed.notify_one();
            };
        }

        std::thread::id id() const { return thread.get_id(); }
    };

    template <class T>
    dpp::job fulfil(dpp::task<T> task, std::shared_ptr<std::promise<T>> promise)
    {
        try {
            if constexpr (std::is_void_v<T>) {
                co_await task;
                promise->set_value();
            } else {
                promise->set_value(co_await task);
            }
        } catch (...) {
            promise->set_exception(std::current_exception());
        }
    }

    /* Not dpp::task::sync_wait(), which can miss its wakeup */
    template <class T>
    T wait(dpp::task<T> task)
    {
        auto promise = std::make_shared<std::promise<T>>();
        auto future = promise->get_future();
        fulfil(std::move(task), promise);
        if (future.wait_for(20s) != std::future_status::ready) {
            throw std::runtime_error("the task did not finish");
        }
        return future.get();
    }

    /* As a command would: a coroutine that awaits another */
    dpp::task<std::string> song_of(settings_store& store, dpp::snowflake id)
    {
        auto song = co_await store.co_get(setting_scope::user, id, "song");
        if (!song) {
            co_return "error";
        }
        co_return song->value_or("none");
    }

    static_assert(task_sender<decltype(std::declval<db_worker&>().run("", [] {}))>);

    /* The errors have to fit in the task's std::expected */
    struct other_error
    {
        using sender_concept = async::sender_tag;
        template <class, class...>
        static consteval auto get_completion_signatures()
        {
            return async::completion_signatures<async::set_value_t(), async::set_error_t(std::exception_ptr)>{};
        }
    };
    static_assert(not task_sender<other_error>);
}

int main()
{
    using namespace boost::ut;

    "A coroutine continues on the executor, not on the database thread"_test = [] {
        executor pool;
        db_worker worker;
        std::thread::id db_thread;
        auto id = wait([](db_worker& worker, resume_fn resume, std::thread::id& db_thread) -> dpp::task<std::thread::id> {
            auto v = co_await as_task(worker.run("op", [&] { db_thread = std::this_thread::get_id(); return 39; }), resume);
            expect(v.has_value() && *v == 39);
            co_return std::this_thread::get_id();
        }(worker, pool.resume(), db_thread));
        expect(id == pool.id());
        expect(id != db_thread);
    };

    "An error is the expected's, and a stop is thrown"_test = [] {
        executor pool;
        db_worker worker;
        auto failed = wait(as_task(worker.run("op", [] {
            throw std::system_error(std::make_error_code(std::errc::no_space_on_device));
        }), pool.resume()));
        expect(not failed.has_value() && failed.error() == std::errc::no_space_on_device);

        std::stop_source stop;
        stop.request_stop();
        bool ran = false;
        expect(throws<dpp::task_cancelled_exception>([&] {
            std::ignore = wait(as_task(worker.run("op", [&] { ran = true; }), pool.resume(), stop.get_token()));
        }));
        expect(not ran);
    };

    "A task can finish before it is awaited"_test = [] {
        executor pool;
        db_worker worker;
        auto task = as_task(worker.run("op", [] { return 39; }), pool.resume());
        std::this_thread::sleep_for(50ms);
        expect(wait(std::move(task)) == 39);
    };

    "A dropped task's query still runs"_test = [] {
        executor pool;
        db_worker worker;
        std::binary_semaphore began{0}, go_on{0};
        bool finished = false;
        {
            auto task = as_task(worker.run("op", [&] { began.release(); go_on.acquire(); finished = true; }), pool.resume());
            began.acquire();
        }
        go_on.release();
        worker.close();
        expect(finished);
    };

    "Thousands of awaits in a row"_test = [] {
        executor pool;
        db_worker worker;
        auto sum = wait([](db_worker& worker, resume_fn resume) -> dpp::task<int> {
            int sum = 0;
            for (int i = 0; i < 10000; ++i) {
                sum += (co_await as_task(worker.run("op", [] { return 1; }), resume)).value();
            }
            co_return sum;
        }(worker, pool.resume()));
        expect(eq(10000, sum));
    };

    "The store sets, gets and erases"_test = [] {
        temp_dir dir;
        executor pool;
        settings_store store{dir.path / "t.db", pool.resume()};
        const dpp::snowflake id{1234567890123456789};
        expect(wait(song_of(store, id)) == "none"s);
        expect(wait(store.co_set(setting_scope::user, id, "song", "ODDS&ENDS")).has_value());
        expect(wait(song_of(store, id)) == "ODDS&ENDS"s);
        expect(same(wait(store.co_get_all(setting_scope::user, id)).value(), {{"song", "ODDS&ENDS"}}));
        expect(wait(store.co_get_all(setting_scope::guild, id))->empty());
        expect(wait(store.co_change(setting_scope::user, id, "song", "Melt", {39, "miku", 10})).value() == "ODDS&ENDS"s);
        /* It is new */
        expect(eq(0, wait(store.co_expire_changes()).value()));
        expect(wait(song_of(store, id)) == "Melt"s);
        expect(wait(store.co_erase(setting_scope::user, id, "song")) == true);
        expect(wait(store.co_erase(setting_scope::user, id, "song")) == false);
    };

    "After close() a command's coroutine is cancelled, and writes are kept"_test = [] {
        temp_dir dir;
        executor pool;
        const dpp::snowflake id{39};
        {
            settings_store store{dir.path / "t.db", pool.resume()};
            std::vector<dpp::task<std::expected<void, std::error_code>>> writes;
            for (int i = 0; i < 20; ++i) {
                writes.push_back(store.co_set(setting_scope::user, id, std::to_string(i), "v"));
            }
            store.close();
            for (auto& write : writes) {
                expect(wait(std::move(write)).has_value());
            }
            expect(throws<dpp::task_cancelled_exception>([&] { std::ignore = wait(song_of(store, id)); }));
        }
        settings_store store{dir.path / "t.db", pool.resume()};
        expect(eq(20UZ, wait(store.co_get_all(setting_scope::user, id))->size()));
    };

    "The store sets a channel's pins"_test = [] {
        temp_dir dir;
        executor pool;
        settings_store store{dir.path / "t.db", pool.resume()};
        const dpp::snowflake channel{1234567890123456789}, id{39};
        const post p{"setlist", "{}", channel, 7, {{id, 1}}};
        const auto changes = wait(store.co_set_pins(channel, {id}, {p})).value();
        expect(eq(1, changes.pinned));
        expect(eq(0, changes.unpinned));
        expect(eq(1UZ, wait(store.co_pinned_posts())->size()));
        expect(wait(store.co_set_content_hash(id, 3939)) == true);
        expect(wait(store.co_pinned_posts())->at(0).messages.at(0).content_hash == 3939u);
        expect(eq(1, wait(store.co_set_pins(channel, {}, {}))->unpinned));
        expect(wait(store.co_pinned_posts())->empty());
        expect(eq(1UZ, wait(store.co_posts_in(channel))->size()));
        expect(wait(store.co_erase_message(id)) == true);
        expect(wait(store.co_posts_in(channel))->empty());
    };

    "The store counts, checks itself, and tells the observer its operations"_test = [] {
        struct recorder : db_observer
        {
            std::vector<std::string_view> ops;
            void on_finished(const db_report& r) noexcept override { ops.push_back(r.op); }
        };
        temp_dir dir;
        executor pool;
        recorder seen;
        settings_store store{dir.path / "t.db", pool.resume(), &seen};
        expect(eq(0, wait(store.co_count_settings())->guild.settings));
        expect(wait(store.co_quick_check())->empty());
        store.close();
        expect(seen.ops == std::vector{"count_settings"sv, "quick_check"sv});
    };

    "The store keeps and erases who attended what"_test = [] {
        temp_dir dir;
        executor pool;
        settings_store store{dir.path / "t.db", pool.resume()};
        const dpp::snowflake id{1234567890123456789};
        const auto saved = wait(store.co_set_attended(id, {"a", "b"}, {"c"})).value();
        expect(eq(2, saved.added) and eq(0, saved.removed));
        expect(wait(store.co_attended(id)).value() == std::set{"a"s, "b"s});
        expect(eq(2, wait(store.co_stored_about(id, std::nullopt))->shows));
        expect(eq(2, wait(store.co_erase_user(id, std::nullopt))->shows));
        expect(wait(store.co_attended(id))->empty());
        /* It is new */
        expect(eq(0, wait(store.co_expire_erasures()).value()));
    };
}
