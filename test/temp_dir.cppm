export module temp_dir;

import std;

/* An empty directory that is gone after the test */
export class temp_dir
{
public:
    temp_dir()
    {
        std::random_device rd;
        path = std::filesystem::temp_directory_path() / std::format("songbot-test-{:08x}{:08x}", rd(), rd());
        std::filesystem::create_directory(path);
    }

    ~temp_dir()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    temp_dir(temp_dir&&) = delete;

    std::filesystem::path path;
};
