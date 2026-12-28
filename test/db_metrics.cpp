import std;
import boost.ut;
import prometheus;
import db_worker;
import settings_db;
import db_metrics;
import temp_dir;

namespace
{
    using namespace std::literals;

    constexpr auto names = std::to_array<std::string_view>({"get", "set"});

    struct sqlite_like : std::error_category
    {
        const char* name() const noexcept override { return "SQLite error"; }
        std::string message(int) const override { return ""; }
    };

    /* As "name{label=value,...}", with a histogram's count */
    std::map<std::string, double> values(const db_metrics& m)
    {
        std::map<std::string, double> found;
        for (const auto& family : m.registry()->Collect()) {
            for (const auto& metric : family.metric) {
                std::string labels;
                for (const auto& label : metric.label) {
                    labels += std::format("{}{}={}", labels.empty() ? "" : ",", label.name, label.value);
                }
                found[std::format("{}{{{}}}", family.name.substr("songbot_db_"sv.size()), labels)] =
                    family.type == prometheus::MetricType::Histogram ? static_cast<double>(metric.histogram.sample_count)
                    : family.type == prometheus::MetricType::Counter ? metric.counter.value
                                                                      : metric.gauge.value;
            }
        }
        return found;
    }
}

int main()
{
    using namespace boost::ut;

    "Counters are there before the first operation, gauges only with a value"_test = [] {
        const db_metrics m{names};
        const auto v = values(m);
        expect(v.contains("operations_total{op=get,result=error}"));
        expect(v.contains("errors_total{code=CORRUPT}"));
        expect(v.contains("execute_seconds{op=set}"));
        expect(not v.contains("quick_check_ok{}"));
        expect(not v.contains("settings{scope=guild}"));
    };

    "Every outcome is counted"_test = [] {
        db_metrics m{names};
        const sqlite_like sqlite;
        m.on_finished({"get", db_outcome::value, {}, 1ms, 1ms});
        m.on_finished({"set", db_outcome::error, {11, sqlite}, 1ms, 1ms});
        /* SQLITE_IOERR_WRITE */
        m.on_finished({"set", db_outcome::error, {778, sqlite}, 1ms, 1ms});
        m.on_finished({"set", db_outcome::error, std::make_error_code(std::errc::io_error), 1ms, 1ms});
        m.on_finished({"set", db_outcome::stopped, {}, 0ms, 0ms});
        m.on_finished({"new", db_outcome::value, {}, 1ms, 1ms});
        auto v = values(m);
        expect(eq(1.0, v["operations_total{op=get,result=value}"]));
        expect(eq(3.0, v["operations_total{op=set,result=error}"]));
        expect(eq(1.0, v["operations_total{op=set,result=stopped}"]));
        expect(eq(1.0, v["operations_total{op=other,result=value}"]));
        expect(eq(1.0, v["errors_total{code=CORRUPT}"]));
        expect(eq(1.0, v["errors_total{code=IOERR}"]));
        expect(eq(1.0, v["errors_total{code=other}"]));
        /* Without the one that never ran */
        expect(eq(3.0, v["execute_seconds{op=set}"]));
        expect(eq(5.0, v["queue_wait_seconds{}"]));
    };

    "SQLite's errors are recognized"_test = [] {
        temp_dir dir;
        db_metrics m{names};
        {
            std::ofstream{dir.path / "t.db"} << std::string(4096, 'x');
        }
        try {
            settings_db{dir.path / "t.db"};
        } catch (const std::system_error& e) {
            m.on_finished({"get", db_outcome::error, e.code(), 1ms, 1ms});
        }
        expect(eq(1.0, values(m)["errors_total{code=NOTADB}"]));
    };

    "The gauges"_test = [] {
        temp_dir dir;
        db_metrics m{names};
        const auto path = dir.path / "t.db";
        settings_db db{path};
        db.set(setting_scope::guild, 39, "k", "v");
        m.update_file_sizes(path);
        m.set_counts(db.count_settings());
        m.set_quick_check(false, std::chrono::system_clock::time_point{39s});
        m.set_oldest_operation_age(1500ms);
        auto v = values(m);
        expect(v["file_bytes{file=wal}"] > 0.0);
        expect(eq(static_cast<double>(std::filesystem::file_size(path)), v["file_bytes{file=main}"]));
        expect(eq(1.0, v["settings{scope=guild}"]));
        expect(eq(0.0, v.at("settings{scope=user}")));
        expect(eq(1.0, v["owners{scope=guild}"]));
        expect(eq(0.0, v.at("quick_check_ok{}")));
        expect(eq(39.0, v["quick_check_timestamp_seconds{}"]));
        expect(eq(1.5, v["oldest_operation_age_seconds{}"]));
        m.update_file_sizes(dir.path / "none");
        expect(eq(0.0, values(m).at("file_bytes{file=main}")));
    };
}
