# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Songbot is a Discord bot for querying a database of Hatsune Miku songs that appeared in live concerts (Miku Expo, Magical Mirai, Snow Miku, etc.). The song and concert databases are implemented as compile-time `constexpr std::array` structures in C++26 modules — data is static and baked in at compile time rather than loaded from a runtime database.

## Build Commands

The build needs `meson-with-modules` (git.miku/rpms/meson-with-modules, whose README is the guide to the module keywords), not Fedora's `meson`. Don't use one build directory with both.

```bash
meson-with-modules setup build                          # Configure build directory
meson-with-modules compile -C build                     # Compile the project
meson-with-modules test -C build                        # Run all tests
meson-with-modules test -C build --test-args="-v"       # Run tests verbosely
```

To build the VocaDB scraper/data generator (only needed when regenerating song/concert data):
```bash
meson-with-modules setup build -Dbuild_anidb_sourcegen=true
meson-with-modules compile -C build
```

## Architecture

### Module System

The project uses C++26 modules extensively. There are three categories:

1. **Domain modules** (`src/*.cppm`) — `songs`, `concerts`, `errors` and the games — define the core data types and logic. `text` (casefolding, markdown) and `tables` (building constexpr tables) are their helpers. `markup` is how a song reads in Discord: the formatter, the emoji and the autocomplete text. See "Where the Data Is".
2. **Wrapper modules** (`src/prometheus.cppm`, `src/uni_algo.cppm`) — wrap third-party library headers into modules for clean importing. `dpp` and `magic_enum` are not among them: they are the libraries' own module files (D++'s `include/dpp/dpp.cppm`, magic_enum's `/usr/share/magic_enum/magic_enum.cppm`), compiled from the subproject or the installed package.
3. **VocaDB data** — `vocadb` and `localvoid` are handwritten interfaces, and `vocadb.queries` the questions the bot asks. The data behind them is in `src/gen/*.cpp`: generated implementation units that are checked into the repo and should not be hand-edited; regenerate via the scraper. `libsongbot-vocadb.so` holds the interfaces and the data and nothing else, so that its container layer only changes with them: put queries in `vocadb_queries_lib`.

Modules are built by Meson's own C++ modules support: a `.cppm` goes in a library's sources, and whatever imports the module lists that library in `link_with`. `import std` comes from `std_dep`, which every target takes. A header unit (`import "x.h"`) is declared in the `cpp_header_units` of the target importing it.

Language flags and defines go in `add_project_arguments` in the root `meson.build`, not on single targets: Meson recompiles a module interface for each differing set of flags among its importers. `ls build/meson-private | grep bmi@` lists such recompiles and should print nothing.

### Where the Data Is

An interface declares each table as a `std::span` and an implementation unit defines it, so new data doesn't recompile what uses it:

- **Songs**: `src/songs-table.cppm`, in any order. A private module that only the implementation units of `songs` and `games` import. `songs-lookup.cpp` casefolds, sorts and checks it.
- **Concerts and setlists**: `src/concerts-setlists.cpp`, an internal partition that only `concerts`' implementation units import. A new tour also needs a `ConcertTour` in `src/concerts.cppm`.
- **Shows**: `src/concerts-schedule.cpp`, every one since 2009: when, where, and which variants of the setlist it played. `src/concerts-shows.cpp` has what is asked about them, such as `get_setlist(show)`. A new tour also needs a name in its `tour_title()`.
- **Which show played what**: a track with a `variant` ("Set A", "Osaka", "Day 2&3") was played only at the shows that list the same text. Several are joined with `&` and no spaces ("London&Paris&Berlin"); if it was every show but one, "Except Beijing Night". When a setlist with variants is added, add them to its shows. `test/concerts.cpp` checks that every show has one song at each position.
- `show_key()` is made to be stored. Don't change dates or `ConcertTour` names, or add an earlier show to a day, without converting what is stored.
- **Costumes**: `src/costumes-table.cpp`, in the order of `enum class Costume` in `src/costumes.cppm`. A track says who wore what with `SetlistTrack{ ... }.wearing({MIKU_CUTE, RIN_CUTE})`; without one it was the default costume, or we don't know. The pictures are `res/costume_pic_*`, named after a hash of their URL, so that a changed URL is fetched again (a picture that isn't online has a "file:" name instead, and is put there by hand); `find_costume_picture()` in the module `costumes.pictures` finds them. They are in `libsongbot-costumes.so`, which has a container layer of its own like the VocaDB data, so nothing else goes in it. `src/concerts-costumes.cpp` answers which costume was worn for what, and searches them for `/module`.
- **Project DIVA and SEKAI**: `src/games-diva.cpp`, `src/games-sekai.cpp`.

`Containerfile` holds the setlists and the schedule back to its second stage, and its placeholders repeat their module declarations and imports. Keep the two in step.

### Command Handling

Each Discord slash command is a class derived from `iface_command` in the module `bot` (`src/bot.cppm`), which also has what the commands run on: the `context` with the connection, metrics and log, and the helpers for replying. It is built on the small modules `config`, `systemd` and `netstat`. `bot` knows no command: `make_commands()` in `src/commands.cpp` creates them and `main.cpp` hands them over. Commands implement `on_slashcommand()` (a `dpp::task<void>` coroutine) and optionally `on_autocomplete()`.

To add one, create `src/{name}_command.cpp`, an implementation unit of `commands` with the class in an anonymous namespace and a `make_{name}_command()` after it. Declare that in `src/commands-factories.cpp`, call it in `src/commands.cpp`, and add the file to `meson.build`. What several commands share is declared in the internal partitions `src/commands-*.cpp` and defined in the file of the same name without the prefix.

### Settings Store

An SQLite file, awaitable from commands: the modules `settings`, `settings_db`, `db_worker`, `async` and `dpp_sender`. It has the settings of Discord servers (`guild_settings`, changed with `/config`), room for those of users, the shows that users attended (`/attended`), and which public posts are pinned (with the module `posts`). The bot runs without it if no database is configured. Read `docs/settings-store.md` before using or changing it: how to call it and add queries, the tables, and the plans for backup and metrics.

Change a setting only with `co_change_setting()`, which records who changed what for 30 days. Usernames and user IDs never go in the log: the privacy policy (mikutime.link/bot/privacy/) says so. Whatever is stored about a user has to be erased by `settings_db::erase_user()`, which `/erase-my-data` calls. A command that would give away a running tour asks `co_spoilers_ok()` whether the channel is one where that is fine.

A command posts in public with `post_publicly()`, not `reply_and_followup()`, so that a pin is recognized. If the command overrides `render_post()`, as the setlists do, its pinned posts are edited when what they should say changes.

### Data Pipeline

The scraper tool (`src/scraper*`) fetches from the VocaDB API and lvchart.com into `res/`, and generates the `.cpp` files in `src/gen/`. The generated data is committed to avoid scraping on every build. `vocadb-scraper vocadb` and `vocadb-scraper lvchart` do one half each, and `vocadb-scraper costumes` fetches the pictures of costumes that are new or have a new URL, and removes those that no costume has any more; without an argument it does all.

CI runs it, so there is no need to build it to add a song or concert:

- `vocadb-data.yml` commits the VocaDB data of a new song or concert, or the picture of a costume, to its pull request's branch, or to `main` if it was pushed there. After pushing a new song to `main`, expect that extra commit: `git pull --rebase` before the next push. `tools/vocadb-missing.py` lists what has not been scraped yet.
- `lvchart_update.yml` commits new weekly charts to `main`.

### Dependencies

- **D++ (dpp)** — Discord bot framework; async ops use `dpp::task<void>` coroutines. See "RPMs from git.miku/rpms" below.
- **magic_enum** — Enum reflection for virtual singer enums. Not a wrap: the `magic_enum-devel` RPM from git.miku/rpms/magic_enum, whose updates reach CI with the next SDK rebuild
- **uni-algo** — Unicode normalization for song name matching. See "RPMs from git.miku/rpms" below.
- **prometheus-cpp** — Metrics/monitoring. See "RPMs from git.miku/rpms" below.
- **sqlite_orm** — SQLite, for the settings store. AGPL. See "RPMs from git.miku/rpms" below.
- **stdexec** — Fedora's, for one test of the settings store
- **libsystemd** — `sd_notify` readiness notification
- **boost::ut** — Unit test framework (compiled as a module in `test/ut.cppm`). See "RPMs from git.miku/rpms" below.

**RPMs from git.miku/rpms:** `magic_enum-devel`, `dpp-static` (static, with songbot's D++ patches), `uni-algo-devel` and `ut-devel` (header-only), `sqlite_orm-devel` (header-only, with a patch that its module needs for `-freflection`), and `prometheus-cpp-devel` (shared, so `songbot-runtime` has `prometheus-cpp`). There are no wraps for them: change them in their own repositories. A published version reaches CI with the next `sdk-update.yml` run, on Mondays or dispatched by hand.

## The Bot's Website

mikutime.link has pages about the bot that describe what this code does. They are in another repository, [talisein/mikutime](https://git.miku/talisein/mikutime) (cloned at `~/git/websites/mikutime`), and nothing updates them by itself. When a change here makes one of them wrong, say so and change it too:

| Page | Update it when |
|---|---|
| `content/bot.md`, /bot/ | a command is added, removed or renamed, or its options change; who sees or may post an answer changes; the spoiler rules, `/config`, or the permissions that the bot needs change |
| `content/bot-privacy.md`, /bot/privacy/ | the bot stores, logs or sends anything new, above all about users; how long something is kept, or what is in the backups, changes; the hosting changes |
| `content/bot-terms.md`, /bot/terms/ | the license or the data sources change |
| `content/modules.md`, /modules/ | what `costumes.json` has changes. New costumes and pictures get there by themselves |

The privacy policy makes promises, so **it has to be live before a change that stores something new about users is deployed**. A push to `main` deploys, here and there. Change the "In effect from" date at the top of the policy or the terms with each change. What it promises about `/config` is in `docs/settings-store.md`, "Who changed what".

## Notes

`docs/` holds longer notes for people and agents. A change there alone starts no workflow, so nothing that is built or published belongs in it.

- `docs/settings-store.md` — the SQLite settings store
- `docs/setlist-conflicts.md` — where our concert data and VocaDB disagree, and what is still unknown
- `docs/costumes.md`, `docs/costumes.tsv` — which costume was worn for which song, where that is from, and what is uncertain. What the bot has of it: see "Costumes"
- `docs/costume-pictures-todo.md` — which pictures of costumes should be replaced by better ones, and how
- `docs/dpp-compile-time.md` — why files that use D++ compile slowly

## Testing

Tests live in `test/` and use Boost.UT. Tests exercise the constexpr data structures (songs, concerts) and can validate compile-time correctness. Add new test files to `test/meson.build`.

`build/test/preview_commands` prints what a command would answer, without Discord: `preview_commands setlistmodules event=MM2017` for one that has a `render_post()`, and `preview_commands module popipo` for what it suggests after typing that. It shows the text, not how Discord lays it out.

## C++ Style Notes

- C++26 standard; use modules (`import`) rather than headers where possible
- Async command handlers must be `dpp::task<void>` coroutines
- Song/concert data additions go in `src/gen/` (via scraper) or by hand-editing the constexpr arrays if small
