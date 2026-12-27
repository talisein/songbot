import std;
import boost.ut;
import posts;

namespace
{
    using namespace std::literals;

    post make_post(std::uint64_t channel_id, std::initializer_list<std::uint64_t> ids)
    {
        post p{"setlist", R"({"event":"ME2026EU"})", channel_id, 1, {}};
        for (const auto id : ids) {
            p.messages.push_back({id, static_cast<int>(p.messages.size()) + 1});
        }
        return p;
    }

    /* As "id:number ...", with a | between posts, which boost.ut can print */
    std::string messages_in(const recent_posts& recent, std::uint64_t channel_id)
    {
        std::string messages;
        for (const auto& p : recent.in_channel(channel_id)) {
            messages += messages.empty() ? "" : "|";
            for (const auto& m : p.messages) {
                messages += std::format(" {}:{}", m.id, m.number);
            }
        }
        return messages;
    }
}

int main()
{
    using namespace boost::ut;

    "Posts are found by their channel, oldest first"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {3, 1, 2}));
        recent.add(make_post(20, {4}));
        recent.add(make_post(10, {5}));
        expect(messages_in(recent, 10) == " 3:1 1:2 2:3| 5:1"s);
        expect(messages_in(recent, 20) == " 4:1"s);
        expect(recent.in_channel(30).empty());
        expect(recent.in_channel(20).at(0).command == "setlist"s);
    };

    "Forgetting a message keeps the numbers of the others"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {1, 2, 3}));
        recent.forget(1);
        expect(messages_in(recent, 10) == " 2:2 3:3"s);
        recent.forget(39);
        recent.forget(2);
        recent.forget(3);
        expect(recent.in_channel(10).empty());
    };

    "The oldest post is dropped when there are too many"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {1, 2}));
        for (std::uint64_t i = 0; i < recent_posts::capacity - 1; ++i) {
            recent.add(make_post(20, {100 + i}));
        }
        expect(eq(1UZ, recent.in_channel(10).size()));
        recent.add(make_post(20, {50}));
        expect(recent.in_channel(10).empty());
        expect(eq(recent_posts::capacity, recent.in_channel(20).size()));
        /* The IDs are gone too */
        recent.forget(1);
        expect(eq(recent_posts::capacity, recent.in_channel(20).size()));
    };

    "Checks of a channel don't overlap, and none is lost"_test = [] {
        channel_checks checks;
        expect(checks.begin(10));
        expect(checks.begin(20));
        expect(not checks.begin(10));
        expect(not checks.begin(10));
        expect(checks.again(10)); // once for both
        expect(not checks.again(20));
        expect(not checks.begin(10));
        expect(checks.again(10));
        expect(not checks.again(10));
        expect(checks.begin(10));
    };

    "Threads can add at the same time"_test = [] {
        constexpr std::uint64_t threads = 4, each = 200;
        static_assert(threads * each <= recent_posts::capacity);
        recent_posts recent;
        {
            std::vector<std::jthread> running;
            for (std::uint64_t t = 0; t < threads; ++t) {
                running.emplace_back([&recent, t] {
                    for (std::uint64_t i = 0; i < each; ++i) {
                        recent.add(make_post(t, {t * each + i}));
                    }
                });
            }
        }
        std::set<std::uint64_t> found;
        for (std::uint64_t t = 0; t < threads; ++t) {
            for (const auto& p : recent.in_channel(t)) {
                found.insert(p.messages.at(0).id);
            }
        }
        expect(eq(threads * each, found.size()));
    };

    "The posts of a channel are forgotten"_test = [] {
        recent_posts recent;
        recent.add({"setlist", "{}", 10, 0, {{1, 1}, {2, 2}}});
        recent.add({"setlist", "{}", 20, 0, {{3, 1}}});
        recent.add({"setlist", "{}", 10, 0, {{4, 1}}});
        recent.forget_channel(10);
        expect(recent.in_channel(10).empty());
        expect(eq(1UZ, recent.in_channel(20).size()));
        /* Their messages are unknown too */
        recent.forget(1);
        recent.forget(4);
        recent.forget(3);
        expect(recent.in_channel(20).empty());
    };

    "The message ID is read from Discord's answer"_test = [] {
        expect(message_id_from(R"({"type":0,"id":"1234567890123456789","author":{"id":"39"}})") == 1234567890123456789u);
        expect(message_id_from(R"({"id":"18446744073709551615"})") == std::numeric_limits<std::uint64_t>::max());
        for (const auto body : {R"({"message":"Unknown Webhook","code":10015})"sv, ""sv, "{"sv, "[]"sv, "null"sv,
                                R"({"id":39})"sv, R"({"id":""})"sv, R"({"id":"39x"})"sv,
                                R"({"id":"18446744073709551616"})"sv}) {
            expect(not message_id_from(body).has_value()) << body;
        }
    };

    "Parameters are a JSON object"_test = [] {
        expect(format_parameters({}) == "{}"s);
        expect(format_parameters({{"event", "ME2026EU"}}) == R"({"event":"ME2026EU"})"s);
        expect(format_parameters({{"song", "ワールドイズマイン"}, {"producer", R"(a "b" \c)"}}) ==
               R"({"producer":"a \"b\" \\c","song":"ワールドイズマイン"})"s);
    };

    "Parameters are read back"_test = [] {
        for (const auto& parameters : {post_parameters{}, post_parameters{{"event", "ME2026EU"}, {"spoiler_cover", "false"}},
                                       post_parameters{{"song", "ワールドイズマイン"}, {"producer", R"(a "b" \c)"}}}) {
            expect(parse_parameters(format_parameters(parameters)) == parameters);
        }
        for (const auto json : {""sv, "{"sv, "[]"sv, "null"sv, R"({"event":39})"sv}) {
            expect(not parse_parameters(json).has_value()) << json;
        }
    };

    "The content hash is FNV-1a"_test = [] {
        /* Stored, so it must never change */
        static_assert(hash_content("") == 0xcbf29ce484222325);
        static_assert(hash_content("a") == 0xaf63dc4c8601ec8c);
        static_assert(hash_content("foobar") == 0x85944171f73967e8);
        static_assert(hash_content("bar", hash_content("foo")) == hash_content("foobar"));
        expect(hash_content("\xff") != hash_content("\x7f"));
    };

    "A text is shortened by whole lines"_test = [] {
        expect(shorten("one\ntwo\n", "more", 13) == "one\ntwo\nmore"s);
        expect(shorten("one\ntwo\n", "more", 12) == "one\nmore"s);
        expect(shorten("one\ntwo", "more", 11) == "one\nmore"s);
        expect(shorten("one\ntwo\n", "more", 8) == "more"s);
        expect(shorten("one\n", "more", 0) == "more"s);
        expect(shorten("", "more", 100) == "more"s);
    };
}
