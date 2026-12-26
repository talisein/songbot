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

    /* As "id:number ...", which boost.ut can print */
    std::string messages_of(const std::optional<post>& p)
    {
        std::string messages;
        if (p) {
            for (const auto& m : p->messages) {
                messages += std::format("{}{}:{}", messages.empty() ? "" : " ", m.id, m.number);
            }
        }
        return messages;
    }
}

int main()
{
    using namespace boost::ut;

    "A post is found by each of its messages"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {3, 1, 2}));
        for (std::uint64_t id : {1, 2, 3}) {
            const auto p = recent.find(id);
            expect(fatal(p.has_value()));
            expect(p->command == "setlist"s);
            expect(eq(10UZ, p->channel_id));
            expect(messages_of(p) == "3:1 1:2 2:3"s);
        }
        expect(not recent.find(4).has_value());
    };

    "Two posts of the same setlist are apart"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {1}));
        recent.add(make_post(20, {2}));
        expect(eq(10UZ, recent.find(1).value().channel_id));
        expect(eq(20UZ, recent.find(2).value().channel_id));
    };

    "Forgetting a message keeps the numbers of the others"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {1, 2, 3}));
        recent.forget(1);
        expect(not recent.find(1).has_value());
        expect(messages_of(recent.find(3)) == "2:2 3:3"s);
        recent.forget(39);
        recent.forget(2);
        recent.forget(3);
        expect(not recent.find(2).has_value());
        expect(not recent.find(3).has_value());
    };

    "The oldest post is dropped when there are too many"_test = [] {
        recent_posts recent;
        recent.add(make_post(10, {1, 2}));
        for (std::uint64_t i = 0; i < recent_posts::capacity - 1; ++i) {
            recent.add(make_post(10, {100 + i}));
        }
        expect(recent.find(1).has_value());
        recent.add(make_post(10, {50}));
        expect(not recent.find(1).has_value());
        expect(not recent.find(2).has_value());
        expect(recent.find(100).has_value());
        expect(recent.find(50).has_value());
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
        std::size_t found = 0;
        for (std::uint64_t id = 0; id < threads * each; ++id) {
            const auto p = recent.find(id);
            found += p && p->channel_id == id / each;
        }
        expect(eq(threads * each, found));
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
}
