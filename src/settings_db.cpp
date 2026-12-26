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
module settings_db;

import std;
import sqlite_orm;

using namespace sqlite_orm;

namespace
{
    /* A row per setting, so that a new setting needs no new column. sqlite_orm
     * takes the columns from the members. It does not notice a changed type. */
    struct [[= "setting"_orm_name]] setting_row
    {
        int scope;
        /* A snowflake. SQLite has no unsigned integers. */
        std::int64_t owner_id;
        std::string key;
        std::string value;
    };

    /* For another process holding the file, such as the backup */
    constexpr int busy_timeout_ms = 5000;

    constexpr int synchronous_full = 2;

    auto open_storage(const std::string& path)
    {
        return make_storage(path, connection_control{.open_forever = true},
                            make_table<setting_row>(primary_key(
                                &setting_row::scope, &setting_row::owner_id, &setting_row::key)));
    }

    constexpr bool keeps_data(sync_schema_result r)
    {
        /* Not a list of the bad ones: a result that is new to us isn't safe */
        return r == sync_schema_result::already_in_sync ||
            r == sync_schema_result::new_table_created ||
            r == sync_schema_result::new_columns_added;
    }
}

struct settings_db::impl
{
    decltype(open_storage({})) storage;
};

settings_db::settings_db(const std::filesystem::path& path) :
    p(new impl{open_storage(path.string())})
{
    auto& storage = p->storage;
    storage.pragma.busy_timeout(busy_timeout_ms);

    for (const auto& [table, result] : storage.sync_schema_simulate(true)) {
        if (!keeps_data(result)) {
            throw std::runtime_error(std::format(
                "{}: table {} is not as this version expects, and updating it would lose data",
                path.string(), table));
        }
    }

    /* Readers and the writer don't block each other */
    storage.pragma.journal_mode(journal_mode::WAL);
    /* With WAL, anything less can lose the last writes in a power cut */
    storage.pragma.synchronous(synchronous_full);

    storage.sync_schema(true);
}

settings_db::~settings_db() = default;

std::optional<std::string>
settings_db::get(setting_scope scope, std::uint64_t owner_id, const std::string& key)
{
    auto row = p->storage.get_optional<setting_row>(
        std::to_underlying(scope), static_cast<std::int64_t>(owner_id), key);
    return std::move(row).transform([](setting_row&& r) { return std::move(r.value); });
}

std::map<std::string, std::string>
settings_db::get_all(setting_scope scope, std::uint64_t owner_id)
{
    auto rows = p->storage.get_all<setting_row>(
        where(c(&setting_row::scope) == std::to_underlying(scope) and
              c(&setting_row::owner_id) == static_cast<std::int64_t>(owner_id)));
    std::map<std::string, std::string> settings;
    for (auto& row : rows) {
        settings.emplace(std::move(row.key), std::move(row.value));
    }
    return settings;
}

void
settings_db::set(setting_scope scope, std::uint64_t owner_id, std::string key, std::string value)
{
    p->storage.replace(setting_row{
        std::to_underlying(scope), static_cast<std::int64_t>(owner_id), std::move(key), std::move(value)});
}

bool
settings_db::erase(setting_scope scope, std::uint64_t owner_id, const std::string& key)
{
    p->storage.remove<setting_row>(std::to_underlying(scope), static_cast<std::int64_t>(owner_id), key);
    return p->storage.changes() > 0;
}
