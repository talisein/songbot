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

    std::chrono::sys_seconds at(int s) { return std::chrono::sys_seconds{std::chrono::seconds{s}}; }

    std::string counts(const user_data& d) { return std::format("{} {} {}", d.shows, d.settings, d.posts); }

    std::vector<std::string> tables(const std::filesystem::path& path)
    {
        return sql(path, "SELECT name FROM sqlite_schema WHERE type = 'table' ORDER BY name");
    }

    /* As "table.column" */
    std::vector<std::string> columns(const std::filesystem::path& path)
    {
        return sql(path, "SELECT m.name || '.' || c.name FROM sqlite_schema m, pragma_table_info(m.name) c"
                         " WHERE m.type = 'table' ORDER BY m.name, c.cid");
    }

    /* The columns that have this value in some row */
    std::vector<std::string> columns_with(const std::filesystem::path& path, std::string_view value)
    {
        std::vector<std::string> found;
        for (const auto& column : columns(path)) {
            const auto table = column.substr(0, column.find('.'));
            if (sql(path, std::format("SELECT count(*) FROM {} WHERE {} = '{}'", table, column, value).c_str()) !=
                std::vector{"0"s}) {
                found.push_back(column);
            }
        }
        return found;
    }

    constexpr std::uint64_t miku = 1234567890123456789, miku_dm = 1239999999999999999, rin = 39;

    /* Something in every table, of Miku's, Rin's and a server's */
    void fill(settings_db& db)
    {
        using enum setting_scope;
        db.erase_user(miku, miku_dm, at(1));
        for (const auto id : {miku, rin}) {
            db.set_attended(id, {"MM2024/2024-08-17/1", "ME2025/2025-11-30/1"}, {});
            db.set(user, id, "song", "Melt");
            /* A server can't have a user's ID, but nothing should depend on that */
            db.change(guild, id, "channels", "1", {id, "somebody", 10}, at(100));
        }
        db.set_pins(miku_dm, {1}, {{"setlist", "{}", miku_dm, 0, {{1, 1}, {2, 2}}}});
        db.set_pins(20, {3}, {{"setlist", "{}", 20, 7, {{3, 1}}}});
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

    "Shows are recorded and removed"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        const auto changed = [](const attendance_changes& c) { return std::format("+{} -{}", c.added, c.removed); };
        {
            settings_db db{path};
            expect(db.attended(miku).empty());
            expect(changed(db.set_attended(miku, {"a", "b"}, {"c"})) == "+2 -0"s);
            /* Again changes nothing */
            expect(changed(db.set_attended(miku, {"a", "b"}, {"c"})) == "+0 -0"s);
            expect(sql(path, "SELECT count(*) FROM attendance") == std::vector{"2"s});
            expect(changed(db.set_attended(rin, {"a"}, {})) == "+1 -0"s);
            /* What isn't mentioned stays, such as the key of a show that is gone */
            expect(changed(db.set_attended(miku, {"c"}, {"a"})) == "+1 -1"s);
        }
        settings_db db{path};
        expect(db.attended(miku) == std::set{"b"s, "c"s});
        expect(db.attended(rin) == std::set{"a"s});
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        db.set_attended(max, {"a"}, {});
        expect(db.attended(max) == std::set{"a"s});
        expect(db.erase_user(max, max, at(1)).shows == 1);
        expect(db.attended(max).empty());
    };

    "Erasing a user leaves nothing of theirs but the exceptions"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        fill(db);

        /* IF THIS FAILS, YOU ADDED A TABLE OR A COLUMN. If it is about a user, erase
         * it in erase_user_data() and count it in count_user_data(), and check
         * the privacy policy. Then put some of Miku's in it in fill(), and add
         * it here. */
        const std::vector known{
            "attendance.user_id"s, "attendance.show_key"s,
            "erasure.user_id"s, "erasure.erased_at"s, "erasure.dm_channel_id"s, "erasure.redo"s,
            "post.id"s, "post.command"s, "post.parameters"s, "post.channel_id"s, "post.guild_id"s,
            "post_message.message_id"s, "post_message.post_id"s, "post_message.number"s, "post_message.pinned"s,
            "post_message.content_hash"s,
            "setting.scope"s, "setting.owner_id"s, "setting.key"s, "setting.value"s,
            "setting_change.id"s, "setting_change.changed_at"s, "setting_change.scope"s, "setting_change.owner_id"s,
            "setting_change.key"s, "setting_change.old_value"s, "setting_change.new_value"s, "setting_change.user_id"s,
            "setting_change.username"s, "setting_change.channel_id"s};
        expect(columns(path) == known);
        for (const auto& table : tables(path)) {
            expect(sql(path, std::format("SELECT count(*) > 0 FROM {}", table).c_str()) == std::vector{"1"s}) << table;
        }
        expect(columns_with(path, std::to_string(miku)) ==
               std::vector{"attendance.user_id"s, "erasure.user_id"s, "setting.owner_id"s, "setting_change.owner_id"s,
                           "setting_change.user_id"s});

        expect(counts(db.stored_about(miku, std::nullopt)) == "2 1 0"s);
        expect(counts(db.stored_about(miku, miku_dm)) == "2 1 1"s);
        expect(counts(db.erase_user(miku, miku_dm, at(200))) == "2 1 1"s);
        expect(counts(db.stored_about(miku, miku_dm)) == "0 0 0"s);

        /* setting.owner_id is that of the server */
        expect(columns_with(path, std::to_string(miku)) ==
               std::vector{"erasure.user_id"s, "setting.owner_id"s, "setting_change.owner_id"s, "setting_change.user_id"s});
        expect(db.get_all(user, miku).empty());
        expect(db.get(guild, miku, "channels") == "1"s);
        expect(columns_with(path, std::to_string(miku_dm)) == std::vector{"erasure.dm_channel_id"s});
        expect(count_rows(path) == std::vector{"1"s, "1"s});
        expect(sql(path, "PRAGMA foreign_key_check").empty());

        /* Everybody else's is still there */
        expect(counts(db.stored_about(rin, 20)) == "2 1 0"s);
        expect(eq(1UZ, db.posts_in(20).size()));
    };

    "Without the ID of the direct messages, their posts stay"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        fill(db);
        expect(counts(db.erase_user(miku, std::nullopt, at(200))) == "2 1 0"s);
        expect(eq(1UZ, db.posts_in(miku_dm).size()));
        expect(sql(path, "SELECT dm_channel_id, redo FROM erasure WHERE erased_at = 200") == std::vector{"NULL"s, "0"s});
    };

    "Erasing does all or nothing"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db db{path};
        fill(db);
        expect(sql(path, "CREATE TRIGGER no BEFORE INSERT ON erasure BEGIN SELECT RAISE(ABORT, 'no'); END").empty());
        expect(throws<std::system_error>([&] { db.erase_user(miku, miku_dm, at(200)); }));
        expect(counts(db.stored_about(miku, miku_dm)) == "2 1 1"s);
    };

    "Erased data isn't left in the file"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        const auto has_show = [&path] {
            std::ifstream in{path, std::ios::binary};
            const std::string bytes{std::istreambuf_iterator{in}, {}};
            return bytes.contains("MIKUFES09/2009-08-31/1");
        };
        settings_db db{path};
        db.set_attended(miku, {"MIKUFES09/2009-08-31/1"}, {});
        sql(path, "PRAGMA wal_checkpoint(TRUNCATE)");
        expect(has_show());
        db.erase_user(miku, std::nullopt, at(1));
        sql(path, "PRAGMA wal_checkpoint(TRUNCATE)");
        expect(not has_show());
    };

    "After a restore, what was erased since is erased again"_test = [] {
        temp_dir dir;
        const auto live = dir.path / "live.db", restored = dir.path / "restored.db";
        {
            settings_db db{live};
            fill(db);
            /* Erased before the backup, and recorded again: that has to stay */
            db.erase_user(rin, std::nullopt, at(150));
            db.set_attended(rin, {"new"}, {});
            expect(sql(live, std::format("VACUUM INTO '{}'", restored.string()).c_str()).empty());
            db.erase_user(miku, miku_dm, at(200));
        }
        expect(eq(2UZ, settings_db{restored}.attended(miku).size()));

        /* As in docs/settings-store.md */
        expect(sql(restored, std::format("ATTACH '{}' AS newer;"
                                         "INSERT OR IGNORE INTO erasure"
                                         " SELECT user_id, erased_at, dm_channel_id, 1 FROM newer.erasure",
                                         live.string()).c_str()).empty());
        expect(sql(restored, "SELECT user_id FROM erasure WHERE redo") == std::vector{std::to_string(miku)});
        {
            settings_db db{restored};
            expect(counts(db.stored_about(miku, miku_dm)) == "0 0 0"s);
            expect(db.attended(rin) == std::set{"new"s});
            expect(sql(restored, "SELECT count(*) FROM erasure WHERE redo") == std::vector{"0"s});
            expect(eq(1UZ, db.posts_in(20).size()));
            db.set_attended(miku, {"new"}, {});
        }
        /* Only once */
        expect(settings_db{restored}.attended(miku) == std::set{"new"s});
    };

    "Old records of erasures are forgotten"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        for (const int s : {100, 200, 300}) {
            db.erase_user(miku, std::nullopt, at(s));
        }
        expect(eq(0, db.erase_erasures_before(at(100))));
        expect(eq(2, db.erase_erasures_before(at(300))));
        expect(eq(1, db.erase_erasures_before(at(301))));
    };

    "Settings and their owners are counted by scope"_test = [] {
        temp_dir dir;
        settings_db db{dir.path / "t.db"};
        db.set(user, 1, "a", "v");
        db.set(guild, 1, "a", "v");
        db.set(guild, 1, "b", "v");
        db.set(guild, 2, "a", "v");
        const auto counts = db.count_settings();
        expect(eq(1, counts.user.settings) and eq(1, counts.user.owners));
        expect(eq(3, counts.guild.settings) and eq(2, counts.guild.owners));
    };

    "The check finds a damaged page"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        {
            settings_db db{path};
            for (int i = 0; i < 200; ++i) {
                db.set(guild, static_cast<std::uint64_t>(i), "k", std::string(1000, 'v'));
            }
            expect(db.quick_check().empty());
        }
        const auto middle = std::filesystem::file_size(path) / 4096 / 2 * 4096;
        {
            std::fstream file{path, std::ios::in | std::ios::out | std::ios::binary};
            file.seekp(static_cast<std::streamoff>(middle));
            file << std::string(4096, 'x');
        }
        settings_db db{path};
        expect(not db.quick_check().empty());
    };

    /* The bot sets the global locale to the user's, and sqlite_orm writes some
     * numbers with it */
    "Digit grouping in the global locale does no harm"_test = [] {
        struct grouping : std::numpunct<char>
        {
            char do_thousands_sep() const override { return ','; }
            std::string do_grouping() const override { return "\3"; }
        };
        struct restore_locale
        {
            std::locale previous = std::locale::global(std::locale{std::locale::classic(), new grouping});
            ~restore_locale() { std::locale::global(previous); }
        } restore;
        std::ostringstream probe;
        probe << 5000;
        expect(fatal(eq("5,000"s, probe.str())));

        temp_dir dir;
        const auto path = dir.path / "t.db";
        const std::uint64_t id = 1234567890123456789;
        {
            settings_db db{path};
            db.change(user, id, "k", "v", {id, "miku", id}, at(1700000000));
            db.set_attended(id, {"show"}, {});
            db.set_pins(id, {id + 1}, {make_post(id, {id + 1})});
        }
        /* Again, which compares the tables with those in the file */
        settings_db db{path};
        expect(db.get(user, id, "k") == "v"s);
        expect(db.get_all(user, id).size() == 1UZ);
        expect(counts(db.stored_about(id, std::nullopt)) == "1 1 0"s);
        expect(eq(1UZ, db.posts_in(id).size()));
        expect(eq(0, db.erase_changes_before(at(1700000000))));
        expect(eq(1, db.erase_changes_before(at(1700000001))));
        expect(eq(1, db.count_settings().user.owners));
        expect(db.quick_check().empty());
    };

    /* So that the version before a new table can still use the file */
    "A table that this version doesn't know is left alone"_test = [] {
        temp_dir dir;
        const auto path = dir.path / "t.db";
        settings_db{path}.set(user, 39, "k", "v");
        expect(sql(path, "CREATE TABLE later (a INTEGER); INSERT INTO later VALUES (39)").empty());
        expect(settings_db{path}.get(user, 39, "k") == "v"s);
        expect(sql(path, "SELECT a FROM later") == std::vector{"39"s});
    };
}
