#include <sqlite3.h>

import std;
import boost.ut;
import settings_db;
import temp_dir;

namespace
{
    using namespace std::literals;

    using settings_map = std::map<std::string, std::string>;

    /* boost.ut would try to print the maps, and can't */
    bool same(const settings_map& a, const settings_map& b) { return a == b; }

    /* As another program would, to set up and check files */
    std::vector<std::string> sql(const std::filesystem::path& path, const char* statement)
    {
        sqlite3* db = nullptr;
        std::vector<std::string> values;
        char* message = nullptr;
        if (sqlite3_open(path.c_str(), &db) == SQLITE_OK) {
            sqlite3_exec(db, statement, [](void* out, int n, char** row, char**) {
                for (int i = 0; i < n; ++i) {
                    static_cast<std::vector<std::string>*>(out)->emplace_back(row[i] ? row[i] : "NULL");
                }
                return 0;
            }, &values, &message);
        }
        if (message) {
            values.push_back("error: "s + message);
            sqlite3_free(message);
        }
        sqlite3_close(db);
        return values;
    }
}

int main()
{
    using namespace boost::ut;
    using enum setting_scope;

    "Settings are set, read, replaced and erased"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        expect(not db.get(user, 39, "song").has_value());
        db.set(user, 39, "song", "Tell Your World");
        expect(db.get(user, 39, "song") == "Tell Your World"s);
        db.set(user, 39, "song", "ワールドイズマイン");
        db.set(user, 39, "empty", "");
        expect(db.get(user, 39, "song") == "ワールドイズマイン"s);
        expect(same(db.get_all(user, 39), {{"empty", ""}, {"song", "ワールドイズマイン"}}));
        expect(db.erase(user, 39, "song"));
        expect(not db.erase(user, 39, "song"));
        expect(not db.get(user, 39, "song").has_value());
        expect(db.get(user, 39, "empty") == ""s);
    };

    "Users and servers, and different owners, are apart"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        db.set(user, 1, "k", "user");
        db.set(guild, 1, "k", "guild");
        db.set(user, 2, "k", "other");
        expect(db.get(user, 1, "k") == "user"s);
        expect(db.get(guild, 1, "k") == "guild"s);
        expect(eq(1UZ, db.get_all(guild, 1).size()));
        db.erase(user, 1, "k");
        expect(db.get(guild, 1, "k") == "guild"s);
        expect(db.get(user, 2, "k") == "other"s);
    };

    "Every snowflake fits"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        for (std::uint64_t id : {std::uint64_t{1234567890123456789}, std::numeric_limits<std::uint64_t>::max()}) {
            db.set(user, id, "k", std::to_string(id));
            expect(db.get(user, id, "k") == std::to_string(id));
            expect(eq(1UZ, db.get_all(user, id).size()));
        }
    };

    "Settings are still there after reopening"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db{path}.set(user, 39, "k", "v");
        expect(settings_db{path}.get(user, 39, "k") == "v"s);
    };

    "The file is in WAL mode and another process can read it"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        db.set(user, 39, "k", "v");
        expect(sql(path, "PRAGMA journal_mode") == std::vector{"wal"s});
        expect(sql(path, "SELECT scope, owner_id, key, value FROM setting") == std::vector{"0"s, "39"s, "k"s, "v"s});
        /* What the backup will do, with the bot running */
        const auto copy = dir.path / "copy.db";
        expect(sql(path, std::format("VACUUM INTO '{}'", copy.string()).c_str()).empty());
        expect(sql(copy, "PRAGMA integrity_check") == std::vector{"ok"s});
        expect(settings_db{copy}.get(user, 39, "k") == "v"s);
    };

    "A path that can't be opened throws"_test = [] {
        temp_dir dir;
        expect(throws<std::system_error>([&] { settings_db{dir.path / "missing" / "t.db"}; }));
    };

    "A file that isn't a database throws and is left alone"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        const std::string junk(4096, 'x');
        std::ofstream{path} << junk;
        expect(throws<std::system_error>([&] { settings_db{path}; }));
        std::ifstream in{path};
        expect(std::string{std::istreambuf_iterator{in}, {}} == junk);
    };

    "A table that would lose data is refused, and keeps it"_test = [] {
        for (const char* create : {
                 /* A column this version doesn't know, as a newer one would add */
                 "CREATE TABLE setting (scope INTEGER NOT NULL, owner_id INTEGER NOT NULL, key TEXT NOT NULL,"
                 " value TEXT NOT NULL, extra TEXT, PRIMARY KEY (scope, owner_id, key));"
                 "INSERT INTO setting VALUES (0, 39, 'k', 'v', 'more')",
                 /* A missing column that has no default */
                 "CREATE TABLE setting (scope INTEGER NOT NULL, owner_id INTEGER NOT NULL, key TEXT NOT NULL,"
                 " PRIMARY KEY (scope, owner_id, key));"
                 "INSERT INTO setting VALUES (0, 39, 'k')",
             }) {
            temp_dir dir;
            const auto path = dir.path / "t.db";
            expect(sql(path, create).empty());
            const auto before = sql(path, "SELECT * FROM setting");
            expect(throws<std::runtime_error>([&] { settings_db{path}; }));
            expect(sql(path, "SELECT * FROM setting") == before);
            expect(not before.empty());
        }
    };
}
