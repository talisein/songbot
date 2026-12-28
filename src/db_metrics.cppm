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
/* Prometheus metrics of the settings store: see "Metrics" in
 * docs/settings-store.md. No label is ever an ID or something a user typed. */
export module db_metrics;

import std;
import prometheus;
import db_worker;
import settings_db;

/* Has a registry of its own, to show nothing at all if the database couldn't be
 * opened. Everything can be called from any thread, and nothing asks the
 * database: a scrape must not wait for it. */
export class db_metrics : public db_observer
{
public:
    /* The names of the operations, so that each has its counters from the start:
     * Prometheus doesn't count the step from no counter to 1 as an increase. One
     * that isn't among them counts as "other". */
    explicit db_metrics(std::span<const std::string_view> operations);

    void on_finished(const db_report& report) noexcept override;

    void set_oldest_operation_age(std::chrono::steady_clock::duration age);
    /* Reads the sizes of the file and its write-ahead log */
    void update_file_sizes(const std::filesystem::path& database);
    void set_counts(const settings_counts& counts);
    void set_quick_check(bool ok, std::chrono::system_clock::time_point when);

    /* For prometheus::Exposer, which only keeps a weak_ptr */
    std::shared_ptr<prometheus::Registry> registry() const { return metrics; }

private:
    struct operation_metrics
    {
        prometheus::Counter* value;
        prometheus::Counter* error;
        prometheus::Counter* stopped;
        prometheus::Histogram* execute;
    };

    std::shared_ptr<prometheus::Registry> metrics;
    std::map<std::string_view, operation_metrics> operations;
    /* By SQLite's primary code. The first is for any other error. */
    std::vector<prometheus::Counter*> errors;
    prometheus::Histogram* queue_wait;
    prometheus::Gauge* oldest_operation_age;
    prometheus::Gauge* main_bytes;
    prometheus::Gauge* wal_bytes;
    /* These have no value until there is one: 0 would be a failed check */
    prometheus::Family<prometheus::Gauge>* settings;
    prometheus::Family<prometheus::Gauge>* owners;
    prometheus::Family<prometheus::Gauge>* quick_check_ok;
    prometheus::Family<prometheus::Gauge>* quick_check_timestamp;
};
