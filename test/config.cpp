#include <stdlib.h>

import std;
import boost.ut;
import config;
import temp_dir;

namespace
{
    using namespace std::literals;

    /* The variable is as it was after the test */
    class database_variable
    {
        std::optional<std::string> before;

    public:
        explicit database_variable(const char* value)
        {
            if (const char* old = getenv("SONGBOT_DATABASE")) {
                before = old;
            }
            set(value);
        }
        ~database_variable() { set(before ? before->c_str() : nullptr); }
        database_variable(database_variable&&) = delete;

        static void set(const char* value)
        {
            if (value) {
                setenv("SONGBOT_DATABASE", value, 1);
            } else {
                unsetenv("SONGBOT_DATABASE");
            }
        }
    };

    std::optional<std::filesystem::path> database_from(std::string_view section, const char* variable)
    {
        temp_dir dir;
        database_variable env{variable};
        const auto path = dir.path / "config.ini";
        /* With these two, it doesn't look for credentials elsewhere */
        std::ofstream{path} << "[discord]\napi_token = not-a-real-token\nowner_id = 39\n" << section;
        auto config = get_config(path.string());
        if (!config) {
            std::rethrow_exception(config.error());
        }
        return config->database;
    }
}

int main()
{
    using namespace boost::ut;

    "The database is in config.ini"_test = [] {
        expect(database_from("[database]\npath = /data/a.db\n", nullptr) == std::filesystem::path{"/data/a.db"});
    };

    "Or in the environment"_test = [] {
        expect(database_from("", "/data/b.db") == std::filesystem::path{"/data/b.db"});
        expect(database_from("[database]\npath =\n", "/data/b.db") == std::filesystem::path{"/data/b.db"});
    };

    "config.ini wins"_test = [] {
        expect(database_from("[database]\npath = /data/a.db\n", "/data/b.db") == std::filesystem::path{"/data/a.db"});
    };

    "There need not be one"_test = [] {
        expect(not database_from("", nullptr).has_value());
        expect(not database_from("", "").has_value());
    };
}
