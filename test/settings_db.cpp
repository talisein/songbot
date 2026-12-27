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

    post make_post(std::uint64_t channel_id, std::initializer_list<std::uint64_t> ids)
    {
        post p{"setlist", R"({"event":"ME2026EU"})", channel_id, 7, {}};
        for (const auto id : ids) {
            p.messages.push_back({id, static_cast<int>(p.messages.size()) + 1});
        }
        return p;
    }

    /* As "id:number ...", with a * for pinned, which boost.ut can print */
    std::string messages_of(const post& p)
    {
        std::string messages;
        for (const auto& m : p.messages) {
            messages += std::format("{}{}:{}{}", messages.empty() ? "" : " ", m.id, m.number, m.pinned ? "*" : "");
        }
        return messages;
    }

    std::string changed(const pin_changes& c) { return std::format("+{} -{}", c.pinned, c.unpinned); }

    std::vector<std::string> count_rows(const std::filesystem::path& path)
    {
        return sql(path, "SELECT (SELECT count(*) FROM post), (SELECT count(*) FROM post_message)");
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

    "Changing a setting returns what it was, and records who did it"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        const setting_author miku{1, "miku", 10}, rin{2, "rin", 20};
        const auto at = [](int s) { return std::chrono::sys_seconds{std::chrono::seconds{s}}; };
        expect(not db.change(guild, 39, "channels", "1", miku, at(100)).has_value());
        expect(db.change(guild, 39, "channels", "1,2", rin, at(200)) == "1"s);
        expect(db.get(guild, 39, "channels") == "1,2"s);
        expect(not db.get(user, 39, "channels").has_value());
        /* The same again is no change */
        expect(db.change(guild, 39, "channels", "1,2", miku, at(300)) == "1,2"s);
        expect(db.change(guild, 39, "channels", std::nullopt, miku, at(400)) == "1,2"s);
        expect(not db.get(guild, 39, "channels").has_value());
        expect(not db.change(guild, 39, "channels", std::nullopt, miku, at(500)).has_value());
        expect(sql(path, "SELECT changed_at, scope, owner_id, key, old_value, new_value, user_id, username, channel_id"
                         " FROM setting_change ORDER BY id") ==
               std::vector{"100"s, "1"s, "39"s, "channels"s, "NULL"s, "1"s, "1"s, "miku"s, "10"s,
                           "200"s, "1"s, "39"s, "channels"s, "1"s, "1,2"s, "2"s, "rin"s, "20"s,
                           "400"s, "1"s, "39"s, "channels"s, "1,2"s, "NULL"s, "1"s, "miku"s, "10"s});
    };

    "Old records of changes are erased, and the settings stay"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        const auto at = [](int s) { return std::chrono::sys_seconds{std::chrono::seconds{s}}; };
        for (const int s : {100, 200, 300}) {
            db.change(guild, 39, "k", std::to_string(s), {1, "miku", 10}, at(s));
        }
        expect(eq(0, db.erase_changes_before(at(100))));
        expect(eq(1, db.erase_changes_before(at(200))));
        expect(sql(path, "SELECT changed_at FROM setting_change ORDER BY id") == std::vector{"200"s, "300"s});
        expect(eq(2, db.erase_changes_before(at(1000))));
        expect(eq(0, db.erase_changes_before(at(1000))));
        expect(db.get(guild, 39, "k") == "300"s);
    };

    "A setting doesn't change if it can't be recorded who did it"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        db.set(guild, 39, "k", "old");
        expect(sql(path, "CREATE TRIGGER no BEFORE INSERT ON setting_change BEGIN SELECT RAISE(ABORT, 'no'); END").empty());
        expect(throws<std::system_error>([&] {
            db.change(guild, 39, "k", "new", {1, "miku", 10}, std::chrono::sys_seconds{});
        }));
        expect(db.get(guild, 39, "k") == "old"s);
    };

    "The backup's copy has no records of changes, and can be opened"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db", copy = dir.path / "copy.db";
        settings_db db{path};
        db.change(guild, 39, "k", "v", {1, "hatsunemiku", 10}, std::chrono::sys_seconds{});
        expect(sql(path, std::format("VACUUM INTO '{}'", copy.string()).c_str()).empty());
        /* As songbot-dump does in the repository mksystem */
        expect(sql(copy, "DROP TABLE IF EXISTS setting_change; VACUUM").empty());
        std::ifstream in{copy, std::ios::binary};
        const std::string bytes{std::istreambuf_iterator{in}, {}};
        expect(not bytes.empty() && not bytes.contains("hatsunemiku"));
        settings_db restored{copy};
        expect(restored.get(guild, 39, "k") == "v"s);
        expect(sql(copy, "SELECT count(*) FROM setting_change") == std::vector{"0"s});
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

    "Pinning any message stores the whole post"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        /* The second message has the lower ID, so the order can't come from that */
        const auto p = make_post(10, {200, 100});
        /* 39 is somebody else's */
        expect(changed(db.set_pins(10, {39, 100}, {p})) == "+1 -0"s);
        auto posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(posts[0].command == "setlist"s);
        expect(posts[0].parameters == R"({"event":"ME2026EU"})"s);
        expect(eq(10UZ, posts[0].channel_id));
        expect(eq(7UZ, posts[0].guild_id));
        expect(messages_of(posts[0]) == "200:1 100:2*"s);
        expect(sql(path, "SELECT id FROM post") == std::vector{"200"s});

        /* Again, and the other one */
        expect(changed(db.set_pins(10, {39, 100}, {p})) == "+0 -0"s);
        expect(changed(db.set_pins(10, {39, 100, 200}, {p})) == "+1 -0"s);
        posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(messages_of(posts[0]) == "200:1* 100:2*"s);
        expect(count_rows(path) == std::vector{"1"s, "2"s});

        /* One swapped for the other */
        expect(changed(db.set_pins(10, {200}, {p})) == "+0 -1"s);
        expect(changed(db.set_pins(10, {100}, {p})) == "+1 -1"s);
        expect(messages_of(db.pinned_posts().at(0)) == "200:1 100:2*"s);
    };

    "Only pinned posts of the channel are stored"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        expect(changed(db.set_pins(10, {1}, {})) == "+0 -0"s);
        expect(changed(db.set_pins(10, {1}, {make_post(10, {2}), make_post(20, {1})})) == "+0 -0"s);
        expect(changed(db.set_pins(10, {}, {make_post(10, {2})})) == "+0 -0"s);
        expect(not db.erase_message(1));
        expect(count_rows(path) == std::vector{"0"s, "0"s});
    };

    "An unpinned post is kept, and known when it is pinned again"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        {
            settings_db db{path};
            db.set_pins(10, {1, 2}, {make_post(10, {1, 2})});
            expect(changed(db.set_pins(10, {}, {})) == "+0 -2"s);
            expect(db.pinned_posts().empty());
            expect(messages_of(db.posts_in(10).at(0)) == "1:1 2:2"s);
            expect(count_rows(path) == std::vector{"1"s, "2"s});
        }
        settings_db db{path};
        expect(changed(db.set_pins(10, {2}, {})) == "+1 -0"s);
        expect(messages_of(db.pinned_posts().at(0)) == "1:1 2:2*"s);
    };

    "A post goes with its last message"_test = [] {
        for (const std::uint64_t first : {1, 2}) {
            temp_dir dir;
            const auto path = dir.path / "t.db";
            settings_db db{path};
            const std::uint64_t second = 3 - first;
            db.set_pins(10, {second}, {make_post(10, {1, 2})});
            expect(db.erase_message(first));
            const auto posts = db.pinned_posts();
            expect(fatal(eq(1UZ, posts.size())));
            expect(messages_of(posts[0]) == std::format("{0}:{0}*", second));
            expect(sql(path, "PRAGMA foreign_key_check").empty());
            expect(db.erase_message(second));
            expect(count_rows(path) == std::vector{"0"s, "0"s});
        }
    };

    "The pins of one channel don't touch another's"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        db.set_pins(10, {1}, {make_post(10, {1})});
        db.set_pins(20, {2}, {make_post(20, {2})});
        expect(eq(2UZ, db.pinned_posts().size()));
        expect(eq(1UZ, db.posts_in(10).size()));
        db.set_pins(10, {}, {});
        const auto posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(eq(20UZ, posts[0].channel_id));
    };

    "Every snowflake fits in a post"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        auto p = make_post(max - 1, {max, 1234567890123456789});
        p.guild_id = max - 2;
        expect(changed(db.set_pins(max - 1, {max}, {p})) == "+1 -0"s);
        expect(eq(1UZ, db.posts_in(max - 1).size()));
        const auto posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(eq(max - 1, posts[0].channel_id));
        expect(eq(max - 2, posts[0].guild_id));
        expect(messages_of(posts[0]) == "18446744073709551615:1* 1234567890123456789:2"s);
    };

    "Messages refer to their post"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        db.set_pins(10, {1}, {make_post(10, {1, 2})});
        expect(sql(path, "SELECT \"table\", \"from\", \"to\" FROM pragma_foreign_key_list('post_message')") ==
               std::vector{"post"s, "post_id"s, "id"s});
        expect(sql(path, "PRAGMA foreign_key_check").empty());
    };

    "A file from before posts gains their tables and keeps its settings"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        expect(sql(path,
                   "CREATE TABLE setting (scope INTEGER NOT NULL, owner_id INTEGER NOT NULL, key TEXT NOT NULL,"
                   " value TEXT NOT NULL, PRIMARY KEY (scope, owner_id, key));"
                   "INSERT INTO setting VALUES (0, 39, 'k', 'v')").empty());
        settings_db db{path};
        expect(db.get(user, 39, "k") == "v"s);
        expect(changed(db.set_pins(10, {1}, {make_post(10, {1})})) == "+1 -0"s);
        expect(eq(1UZ, db.pinned_posts().size()));
    };

    "What a message was last sent as is stored"_test = [] {
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        temp_dir dir;
        const auto path = dir.path / "t.db";
        {
            settings_db db{path};
            auto p = make_post(10, {1, 2});
            p.messages[0].content_hash = max;
            db.set_pins(10, {1}, {p});
            const auto messages = db.pinned_posts().at(0).messages;
            expect(messages.at(0).content_hash == max);
            expect(not messages.at(1).content_hash.has_value());

            expect(db.set_content_hash(1, 39));
            expect(db.set_content_hash(2, max - 1));
            expect(not db.set_content_hash(3, 39));
            /* A check of the pins doesn't bring the old one back */
            db.set_pins(10, {1, 2}, {p});
        }
        settings_db db{path};
        const auto posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(messages_of(posts[0]) == "1:1* 2:2*"s);
        expect(posts[0].messages.at(0).content_hash == 39u);
        expect(posts[0].messages.at(1).content_hash == max - 1);
    };

    "A file from before content hashes gains them and keeps its posts"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        {
            settings_db db{path};
            db.set_pins(10, {1}, {make_post(10, {1, 2})});
        }
        expect(sql(path, "ALTER TABLE post_message DROP COLUMN content_hash").empty());
        settings_db db{path};
        const auto posts = db.pinned_posts();
        expect(fatal(eq(1UZ, posts.size())));
        expect(messages_of(posts[0]) == "1:1* 2:2"s);
        expect(not posts[0].messages.at(0).content_hash.has_value());
        expect(db.set_content_hash(1, 39));
        expect(sql(path, "SELECT content_hash FROM post_message ORDER BY number") == std::vector{"39"s, "NULL"s});
    };
}
