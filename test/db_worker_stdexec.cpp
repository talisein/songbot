/* Compiles db_worker against stdexec, the reference implementation of
 * std::execution, in place of src/async.cppm. While this builds and passes,
 * songbot can move to the standard library's by changing async.cppm alone. No
 * modules here, because stdexec only comes as headers. */
#include <stdexec/execution.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <expected>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

namespace async
{
    using stdexec::sender_tag;
    using stdexec::receiver_tag;
    using stdexec::operation_state_tag;
    using stdexec::set_value_t;
    using stdexec::set_error_t;
    using stdexec::set_stopped_t;
    using stdexec::set_value;
    using stdexec::set_error;
    using stdexec::set_stopped;
    using stdexec::connect;
    using stdexec::start;
    using stdexec::get_env;
    using stdexec::get_stop_token;
    using stdexec::get_stop_token_t;
    using stdexec::completion_signatures;
    using stdexec::completion_signatures_of_t;
    using stdexec::connect_result_t;
    using stdexec::env_of_t;
}

#include "../src/db_worker.inl"

namespace
{
    struct environment
    {
        std::stop_token stop;
        std::stop_token query(async::get_stop_token_t) const noexcept { return stop; }
    };

    struct receiver
    {
        using receiver_concept = async::receiver_tag;

        void set_value(int) && noexcept {}
        void set_error(std::error_code) && noexcept {}
        void set_stopped() && noexcept {}
        environment get_env() const noexcept { return {}; }
    };
}

int main()
{
    int failures = 0;
    const auto check = [&](bool ok, const char* what) {
        std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
        failures += !ok;
    };

    db_worker worker;

    auto sender = worker.run("op", [] { return 38; });
    static_assert(stdexec::sender_in<decltype(sender), environment>);
    static_assert(stdexec::sender_to<decltype(sender), receiver>);
    static_assert(stdexec::operation_state<stdexec::connect_result_t<decltype(sender), receiver>>);

    auto value = stdexec::sync_wait(std::move(sender) | stdexec::then([](int i) { return i + 1; }));
    check(value && std::get<0>(*value) == 39, "a value goes through then");

    std::error_code seen;
    stdexec::sync_wait(
        worker.run("op", [] { throw std::system_error(std::make_error_code(std::errc::io_error)); }) |
        stdexec::upon_error([&](auto e) {
            if constexpr (std::same_as<decltype(e), std::error_code>) {
                seen = e;
            }
        }));
    check(seen == std::errc::io_error, "an error goes through upon_error");

    worker.close();
    check(!stdexec::sync_wait(worker.run("op", [] { return 1; })), "a closed worker stops what comes later");

    return failures ? 1 : 0;
}
