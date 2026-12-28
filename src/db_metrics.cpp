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
module db_metrics;

import std;
import prometheus;
import db_worker;
import settings_db;

namespace
{
    constexpr std::string_view other = "other";

    /* SQLITE_ERROR is 1, and so on. The first is for what isn't SQLite's. */
    constexpr std::array<std::string_view, 27> error_codes{
        other, "ERROR", "INTERNAL", "PERM", "ABORT", "BUSY", "LOCKED", "NOMEM", "READONLY", "INTERRUPT",
        "IOERR", "CORRUPT", "NOTFOUND", "FULL", "CANTOPEN", "PROTOCOL", "EMPTY", "SCHEMA", "TOOBIG", "CONSTRAINT",
        "MISMATCH", "MISUSE", "NOLFS", "AUTH", "FORMAT", "RANGE", "NOTADB"};

    std::size_t index_of(const std::error_code& error)
    {
        /* By name, because only settings_db.cpp can import sqlite_orm */
        if (error.category().name() != std::string_view{"SQLite error"}) {
            return 0;
        }
        /* An extended code has the primary one in its lowest byte */
        const auto code = static_cast<std::size_t>(error.value() & 0xff);
        return code < error_codes.size() ? code : 0;
    }

    double in_seconds(std::chrono::duration<double> d) { return d.count(); }

    /* A read takes about 5 us, a durable write about 1.3 ms on a laptop, and
     * waiting for another process is given up after 5 s */
    const prometheus::Histogram::BucketBoundaries buckets{
        0.00001, 0.000025, 0.0001, 0.00025, 0.001, 0.0025, 0.005, 0.01, 0.025, 0.1, 1.0, 5.0};
}

db_metrics::db_metrics(std::span<const std::string_view> names) :
    metrics(std::make_shared<prometheus::Registry>())
{
    auto& operations_total = prometheus::BuildCounter()
        .Name("songbot_db_operations_total")
        .Help("Finished operations of the settings store. A stopped one never ran.")
        .Register(*metrics);
    auto& execute_seconds = prometheus::BuildHistogram()
        .Name("songbot_db_execute_seconds")
        .Help("How long operations of the settings store ran, without the wait before")
        .Register(*metrics);
    const auto add_operation = [&](std::string_view name) {
        const std::string op{name};
        operations.emplace(name, operation_metrics{
            .value = &operations_total.Add({{"op", op}, {"result", "value"}}),
            .error = &operations_total.Add({{"op", op}, {"result", "error"}}),
            .stopped = &operations_total.Add({{"op", op}, {"result", "stopped"}}),
            .execute = &execute_seconds.Add({{"op", op}}, buckets)});
    };
    std::ranges::for_each(names, add_operation);
    add_operation(other);

    auto& errors_total = prometheus::BuildCounter()
        .Name("songbot_db_errors_total")
        .Help("Failed operations of the settings store, by SQLite's primary result code")
        .Register(*metrics);
    for (const auto code : error_codes) {
        errors.push_back(&errors_total.Add({{"code", std::string{code}}}));
    }

    queue_wait = &prometheus::BuildHistogram()
        .Name("songbot_db_queue_wait_seconds")
        .Help("How long operations waited for those before them")
        .Register(*metrics)
        .Add({}, buckets);

    oldest_operation_age = &prometheus::BuildGauge()
        .Name("songbot_db_oldest_operation_age_seconds")
        .Help("Age of the oldest unfinished operation, 0 if there is none. Grows without end if a query hangs.")
        .Register(*metrics)
        .Add({});

    auto& file_bytes = prometheus::BuildGauge()
        .Name("songbot_db_file_bytes")
        .Help("Size of the database file and of its write-ahead log")
        .Register(*metrics);
    main_bytes = &file_bytes.Add({{"file", "main"}});
    wal_bytes = &file_bytes.Add({{"file", "wal"}});

    settings = &prometheus::BuildGauge()
        .Name("songbot_db_settings")
        .Help("Number of stored settings")
        .Register(*metrics);
    owners = &prometheus::BuildGauge()
        .Name("songbot_db_owners")
        .Help("Number of users or servers with a stored setting")
        .Register(*metrics);

    quick_check_ok = &prometheus::BuildGauge()
        .Name("songbot_db_quick_check_ok")
        .Help("Whether the last PRAGMA quick_check found the database intact")
        .Register(*metrics);
    quick_check_timestamp = &prometheus::BuildGauge()
        .Name("songbot_db_quick_check_timestamp_seconds")
        .Help("When the last PRAGMA quick_check finished")
        .Register(*metrics);
}

void
db_metrics::on_finished(const db_report& report) noexcept
{
    auto it = operations.find(report.op);
    if (it == operations.end()) {
        it = operations.find(other);
    }
    const auto& op = it->second;
    if (report.outcome == db_outcome::stopped) {
        op.stopped->Increment();
        return;
    }
    queue_wait->Observe(in_seconds(report.waited));
    op.execute->Observe(in_seconds(report.ran));
    if (report.outcome == db_outcome::error) {
        op.error->Increment();
        errors[index_of(report.error)]->Increment();
    } else {
        op.value->Increment();
    }
}

void
db_metrics::set_oldest_operation_age(std::chrono::steady_clock::duration age)
{
    oldest_operation_age->Set(in_seconds(age));
}

void
db_metrics::update_file_sizes(const std::filesystem::path& database)
{
    const auto set = [](prometheus::Gauge& gauge, const std::filesystem::path& path) {
        std::error_code ec;
        const auto size = std::filesystem::file_size(path, ec);
        /* There is no log after a clean close */
        gauge.Set(ec ? 0 : static_cast<double>(size));
    };
    set(*main_bytes, database);
    auto wal = database;
    wal += "-wal";
    set(*wal_bytes, wal);
}

void
db_metrics::set_counts(const settings_counts& counts)
{
    const auto set = [this](const std::string& scope, const scope_counts& c) {
        settings->Add({{"scope", scope}}).Set(c.settings);
        owners->Add({{"scope", scope}}).Set(c.owners);
    };
    set("user", counts.user);
    set("guild", counts.guild);
}

void
db_metrics::set_quick_check(bool ok, std::chrono::system_clock::time_point when)
{
    quick_check_ok->Add({}).Set(ok);
    quick_check_timestamp->Add({}).Set(in_seconds(when.time_since_epoch()));
}
