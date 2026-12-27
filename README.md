Songbot
=======

A Discord bot for querying a database of Hatsune Miku songs that have appeared
in live concerts (Miku Expo, Magical Mirai, Snow Miku Live, etc.).

The database is implemented as compile-time `constexpr std::array` structures in
C++26 modules — no runtime database, just static data baked in at compile time.
Song data is sourced from [VocaDB](https://vocadb.net/) via a scraper tool that
generates `.cppm` files checked into the repo.


Commands
--------

| Command | Description |
|---|---|
| `/last <song>` | Most recent concert where a song was played, with full history and frequency rank |
| `/setlist <event>` | Complete setlist for a concert event, with VocaDB links per song |
| `/setlistlast <event>` | Setlist annotated with each song's prior performance date or "LIVE DEBUT" |
| `/freq` | Top 25 most frequently performed songs across all concerts (paginated) |
| `/freqtour <series>` | Most frequently performed songs for a specific tour series (paginated) |
| `/nextlive [tour]` | Next upcoming concert with venue, date, and countdown |
| `/config` | Settings of a server, such as its spoiler channels, for those with Manage Channels and the bot's owner |
| `/lvchart [only_new]` | Localvoid's weekly Vocaloid chart with view count changes (paginated) |

Setlists within 36 hours of a concert are marked as spoilers. The `/last`
command suppresses the most recent concert within the same window.

Channels where spoilers are fine can be picked with `/config`. There, nothing is
suppressed, and setlists have no spoiler cover unless whoever posts one asks for it.


Building
--------

Requires GCC 16, [meson-with-modules](https://git.miku/rpms/meson-with-modules)
(Meson with C++ modules support; the stock `meson` rejects these build files), and the following libraries
(`magic_enum`, `dpp`, `prometheus-cpp`, `uni-algo`, `sqlite_orm` and `boost::ut` as packaged in [git.miku/rpms](https://git.miku/rpms)):
`dpp`, `magic_enum`, `uni-algo`, `boost::ut`, `libsystemd`, `openssl`, `zlib`,
`prometheus-cpp`, `sqlite`, `sqlite_orm`, and `stdexec` for a test.

```sh
meson-with-modules setup build
meson-with-modules compile -C build
meson-with-modules test -C build
```

To regenerate the song/concert database from VocaDB:

```sh
meson-with-modules setup build -Dbuild_anidb_sourcegen=true
meson-with-modules compile -C build
./build/src/vocadb-scraper   # writes src/gen/*.cpp
```

Use a fresh build directory if yours was made by the stock `meson`. After a
change under `subprojects/`, `meson-with-modules subprojects update --reset`
brings the unpacked copies up to date.


Configuration
-------------

The bot reads `config.ini` from the working directory at startup.

```ini
[discord]
; Path to a file containing the Discord bot token (preferred over api_token)
api_token_file = /run/secrets/api_token

; Or inline (less preferred)
; api_token = <token>

; Path to a file containing the Discord application public key (for webhook verification)
public_key_file = /run/secrets/public_key

; Or inline
; public_key = <hex key>

; Discord user ID of the bot owner (receives startup/shutdown DMs)
owner_id = 123456789012345678

[database]
; SQLite file for what the bot remembers: which of its posts are pinned.
; It is created if missing, but its directory is not. Without this setting or
; $SONGBOT_DATABASE, nothing is stored.
path = /data/songbot.db
```

### Credential files

If `api_token` / `api_token_file` are absent from the ini, the bot falls back
to reading credentials from files named `api_token`, `public_key`, and
`owner_id` in the first of these directories that exists:

| Environment variable / path | Description |
|---|---|
| `$CREDENTIALS_DIRECTORY` | systemd `LoadCredential=` directory |
| `/run/secrets` | container secrets mount |
| `/var/run/secrets` | alternate container secrets mount |


Runtime
-------

The bot exposes a [Prometheus](https://prometheus.io/) metrics endpoint on port
**3927** and an optional webhook server on port **3939**. It integrates with
systemd (`sd_notify`) for readiness signalling.


License
-------

GNU General Public License v3.0 or later — see [COPYING](COPYING).

The bot links [sqlite_orm](https://github.com/talisein/rpms-sqlite-orm), which is
AGPL-3.0 and patched there. Whoever runs the bot must offer its Discord users the
source of both.
