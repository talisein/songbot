import std;
import boost.ut;
import costumes;
import costumes.pictures;
import songs;

int main()
{
    using namespace boost::ut;
    using namespace std::literals;

    "Costumes are found by their enum"_test = [] {
        const auto& cute = costume_info(Costume::MIKU_CUTE);
        expect(cute.id == Costume::MIKU_CUTE);
        expect(cute.singer == Miku);
        expect(cute.name == "Cute"sv);
        expect(costume_info(Costume::RIN_CUTE).singer == Rin);
        /* A module of the games and a key visual */
        expect(costume_info(Costume::MIKU_MAGICAL_MIRAI).origin == CostumeOrigin::PROJECT_DIVA);
        expect(costume_info(Costume::MIKU_MAGICAL_MIRAI_2018).origin == CostumeOrigin::KEY_VISUAL);
    };

    "Costumes can be told apart"_test = [] {
        std::set<std::pair<Singer, std::string_view>> names;
        for (const auto& costume : costumes) {
            expect(names.emplace(costume.singer, costume.name).second) << costume.name;
            expect(std::popcount(std::to_underlying(costume.singer)) == 1_i) << costume.name;
            expect(!costume.name.empty() && !costume.page_url.empty()) << costume.name;
        }
    };

    "The key of a picture"_test = [] {
        /* Test vectors of FNV-1a. The names of the files depend on it. */
        static_assert(costume_picture_key("") == 0xcbf29ce484222325);
        static_assert(costume_picture_key("a") == 0xaf63dc4c8601ec8c);
        static_assert(costume_picture_key("foobar") == 0x85944171f73967e8);

        /* Different URLs have different keys */
        std::map<std::uint64_t, std::string_view> urls;
        for (const auto& costume : costumes) {
            const auto [it, _] = urls.emplace(costume_picture_key(costume.picture_url), costume.picture_url);
            expect(it->second == costume.picture_url) << costume.name;
        }
    };

    /* Not that every costume has one: that would fail between adding a costume
       and fetching its picture. tools/vocadb-missing.py lists those. */
    "Pictures"_test = [] {
        for (const auto& picture : costume_pictures) {
            expect(!picture.data.empty() && picture.mime_type.starts_with("image/")) << picture.key;
            expect(std::ranges::count(costume_pictures, picture.key, &costume_picture::key) == 1_i);
        }
        for (const auto& costume : costumes) {
            if (const auto* picture = find_costume_picture(costume.id)) {
                expect(picture->key == costume_picture_key(costume.picture_url)) << costume.name;
            }
        }
    };

    return 0;
}
