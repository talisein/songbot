# The settings store

Settings of Discord users and servers, in an SQLite file, for commands to `co_await`. Added 2026-12-26.

The same file has the shows that users attended, and the pinned posts. See "In the bot" before using it in a command.

## Using it

```cpp
import settings;

const auto user = setting_scope::user;    // or setting_scope::guild
const auto id = event.command.usr.id;     // a dpp::snowflake

auto song = co_await store.co_get(user, id, "favourite_song");
if (!song) {
    co_return std::unexpected(song.error());         // the database failed
}
std::string name = song->value_or("Tell Your World"); // no value: not set

auto saved = co_await store.co_set(user, id, "favourite_song", "ODDS&ENDS");
```

| Call | Result, in a `std::expected<..., std::error_code>` |
|---|---|
| `co_get(scope, id, key)` | `std::optional<std::string>` |
| `co_get_all(scope, id)` | `std::map<std::string, std::string>` |
| `co_set(scope, id, key, value)` | nothing; replaces an earlier value |
| `co_erase(scope, id, key)` | `bool`, whether there was one |
| `co_change(scope, id, key, value or nothing, by)` | the earlier `std::optional<std::string>`; sets or erases, and records who did it, in the same step |
| `co_expire_changes()` | `int`, how many records of changes were too old |
| `co_attended(user)` | `std::set<std::string>`, the keys of the shows |
| `co_set_attended(user, present, absent)` | how many were added and removed. Keys in neither list stay |
| `co_stored_about(user, dm_channel)` | `user_data`, how much there is to erase |
| `co_erase_user(user, dm_channel)` | `user_data`, how much was erased. See "Erasing a user's data" |

- **A new setting needs no schema change**, only a new key. Values are strings: convert them in the command.
- **Errors.** SQLite's have their own category and codes. Anything unexpected is
  `songbot_error::database_failure`.
- **Stopped is not an error.** After `close()`, `co_await` throws `dpp::task_cancelled_exception`.
- **Calls start at once**, not at the `co_await`. A dropped task loses its result, but the query still runs.
- **After the `co_await`** the coroutine is on the thread `resume` chose, never on the database thread.
- A successful `co_set` is on disk, and survives a power cut.

## How it fits together

```
command -> settings_store -> as_task (dpp::task) -> db_worker::run (sender) -> settings_db (sqlite_orm)
                             resumes on D++'s pool  value / error / stopped    synchronous
```

| Module | What it does |
|---|---|
| `settings` | `settings_store`, the API above |
| `guild_settings` | The keys of the settings of servers, and the format of their values |
| `posts` | What a post is, and `recent_posts`, the bot's memory of them. Knows neither D++ nor SQLite |
| `settings_db` | The tables and the queries. The only code that sees sqlite_orm, whose module is private to its library |
| `db_worker` | Runs functions one at a time on one thread. Knows neither D++, SQLite nor Prometheus. The code is in `db_worker.inl` |
| `async` | The names from `std::execution` that the others use, until libstdc++ has them |
| `dpp_sender` | `as_task()`, which makes a `dpp::task` of a sender |

**Another query** goes in `settings_db` as an ordinary blocking function, and in `settings_store` as a `co_`
function that passes it to `worker.run("name", checked([...] { ... }))`. The name is for metrics and isn't
copied, so use a literal; in the store, `op("name")`, with the name added to `store_operations`. Capture arguments by value.

**Other blocking work** can use `db_worker` and `as_task` without the settings:

```cpp
auto result = co_await as_task(worker.run("name", [] { return slow(); }), resume);
```

`run()` turns a `std::system_error` into its code, and any other exception into `std::errc::io_error`. Give
`as_task` a `std::stop_token` to cancel work that hasn't begun; what has begun always finishes.

### Adopting std::execution

When libstdc++ has senders (`__cpp_lib_senders`), replace the contents of namespace `async` with
using-declarations; `get_stop_token` comes from `std`, the rest from `std::execution`.
`test/db_worker_stdexec.cpp` shows the list, and compiles the worker against stdexec to prove it works.
`as_task` only takes senders whose errors are all `std::error_code`; `then` and others add
`std::exception_ptr`, which it would have to learn first.

## Changing the tables

The structs `..._row` in `settings_db.cpp` are the tables: sqlite_orm reads their members by reflection.

- **On opening a file**, `sync_schema_simulate()` says what sqlite_orm would do. Unless that is nothing, a new
  table or new columns, the constructor throws and leaves the file alone. sqlite_orm would otherwise drop
  columns or whole tables without asking.
- A new column needs a default (`[[= default_value(...)]]`) or `std::optional`. A string literal can't be a
  `default_value`.
- An older songbot refuses a file that a newer one added a column to, so a rollback would need the backup. It doesn't
  mind a new table, and leaves it alone.
- **A table or column about users** has to be erased in `erase_user_data()`. A test fails until somebody has looked at it.
- **sqlite_orm does not notice a changed type.** Don't change one, nor the numbers of `setting_scope`.
- **`insert(object)` leaves out the primary key.** Use `replace()`, or SQLite picks the ID.
- IDs are stored as `int64`. They come back intact, but SQLite sees those above 2^63 as negative.

## Tests

`test/db_metrics.cpp`, `test/db_worker.cpp`, `test/db_worker_stdexec.cpp`, `test/settings_db.cpp`, `test/settings.cpp`,
`test/guild_settings.cpp` and `test/posts.cpp`. Await with the `wait()` in `test/settings.cpp` and not `dpp::task::sync_wait()`, which can miss its
wakeup.

## Packages

- **`sqlite_orm-devel`** (git.miku/rpms/sqlite_orm), header-only. GCC 16 can't import the module if it was built
  with `-freflection`: "failed to read compiled module cluster: Bad file data". The package's patch works around
  that by listing the columns of sqlite_orm's own built-in tables.
- **`dpp-static`** (git.miku/rpms/dpp) 10.1.7-5 or later. Its `coroutine-races.patch` fixes three bugs that a fast
  query is far likelier to hit than a call to Discord. The worst resumed a coroutine twice, on two threads at
  once, if a task finished just as it was awaited. Its version doesn't tell a patched D++ from an unpatched one.
- **`stdexec-devel`** is Fedora's, for the one test.
- **`sqlite`** in `songbot-runtime`: the library, and the `sqlite3` command for the backup.

## Decisions

- **sqlite_orm**, for its module and its use of reflection. SQLiteCpp and sqlpp23 were the alternatives.
- **A thread, not io_uring.** sqlite_orm's own coroutines need io_uring, which takes a custom seccomp profile and
  an SELinux exception in the container. There is little to gain: a read takes about 5 µs and a durable write
  about 1.3 ms, on a laptop.
- **`dpp::task`, not `dpp::async`**, which wraps D++'s callback API.
- **Known and left alone:** GCC 15 and 16 count references to a coroutine's frame without atomics
  ([PR127320](https://gcc.gnu.org/PR127320)). At worst that leaks one frame, and ThreadSanitizer reports it.

## In the bot

`context::store` holds it, if `config.ini` has a `path` under `[database]` or `$SONGBOT_DATABASE` is set. On 39music
it is `/data/songbot.db`, on the volume `songbot-data`.

- **It is optional.** Without a setting, or if the file can't be used, the bot logs that and runs without it. Check
  `ctx->store` before using it.
- **Lifetime.** It is declared before `bot`, to outlive D++'s threads, and `main` closes it after `bot->start()`
  returns.
- **Cancellation.** `context::on_slashcommand` catches `dpp::task_cancelled_exception`. An event handler of your own
  has to do that too: uncaught, it leaks the event's coroutine.
- **Licence.** sqlite_orm is AGPL-3.0 and patched, so Discord users must be shown where the source is, for example in
  the bot's profile. The public source must match what is deployed, sqlite_orm's patch included.

### Settings of servers

| Key, with `setting_scope::guild` | Value |
|---|---|
| `spoiler_channels` | IDs of channels and categories, in decimal with commas. No row if there are none |

`/config` shows and changes them (`src/config_command.cpp`), for the owner of the bot and who has Manage Channels in the
channel where it is used. Another setting is another section of its message.

- **Change a setting only with `co_change_setting()`**, not with the store's own calls. It records every change, see
  "Who changed what". Setting the same value again isn't recorded.
- `co_spoilers_ok()` is whether spoilers are fine in the channel of an interaction. Threads go with their channel, and
  channels with their category. If the setting can't be read, the answer is no.
- A pinned setlist keeps the cover that it was posted with, whatever its channel becomes later.
- **Check `context::has_settings()`, not only `store`.** With `public_key` set, interactions come by HTTP, and D++ sends
  what the command replied before it first waited for anything. Reading a setting first would lose the reply.

### Who changed what

The table `setting_change` has a row for each change of a setting: `changed_at` (Unix time), `scope`, `owner_id`, `key`,
`old_value`, `new_value`, and `user_id`, `username` and `channel_id` of who changed it.

**The privacy policy, mikutime.link/bot/privacy/, describes this table.** Change them together. It promises:

- **30 days** (`setting_change_retention`). `context::expire_records()` runs at startup and every hour.
- **Not in the log.** That goes to Loki, which keeps it for 18 months. The log only says which setting of which server
  changed. Don't log usernames or user IDs anywhere else either.
- **Not in the backups**, see "Backup".
- **Kept for the 30 days even if the user asks for their data to be deleted**, so that nobody can misuse `/config` and
  then erase the evidence.

To see them, on 39music:

```sh
podman exec songbot sqlite3 -readonly -box /data/songbot.db \
  "SELECT datetime(changed_at, 'unixepoch') AS utc, * FROM setting_change ORDER BY id"
```

Add `WHERE user_id = ...` for somebody who asks for a copy of their data.

### Attended shows

The table `attendance` has a row for each show that a user recorded with `/attended`: `user_id` and `show_key`. That says
where somebody was on a date, so there is no username, server or time of recording.

- `show_key` is from `show_key()` in the module `concerts`. `lookup_show()` finds the show, and `get_setlist(show)` what
  it played.
- **An online show counts once**, however often it was aired: `/attended` records only the first airing. Keys of later
  airings were stored before that rule, so use `merge_airings()` before counting. `/attended` drops them when
  the user saves that tour.
- **`/last` and `/lastp` show some of it in public**: which tours the user who asks heard the song on, and at how many
  shows (`co_attendance()` in `src/history.cpp`). The privacy policy allows that in the public answers to a user's own
  commands, never in those to somebody else's. `/mystats` can be posted to the channel by its user, with the same rule. A spoiler must not show either: count only what the spoiler filter left.
- **A key may be of no show any more**, if the data was corrected. `/attended` says how many there are, and keeps them.
  Don't delete them: the correction may have been wrong, or they can be converted.

### Erasing a user's data

`/erase-my-data` calls `co_erase_user()`, the only place that erases a user's data, in one transaction:

| Erased | Not erased |
|---|---|
| `attendance` | `setting_change`, which expires after 30 days: see "Who changed what" |
| `setting` with `setting_scope::user` | Backups, which expire after about a year |
| Posts pinned in the user's direct messages with the bot, if the command is used there | Those posts, if it is used elsewhere. A post is only known by its channel, not by its user |

**The privacy policy describes this too.** Change them together.

Each erasure is recorded in the table `erasure`, to repeat it after a restore: `user_id`, `erased_at`, `dm_channel_id` if
the posts there were erased, and `redo`. `context::expire_records()` erases these after 400 days (`erasure_retention`),
which has to be longer than any backup is kept.

If somebody asks by email, this erases their data at the next start of the bot, and records it:

```sql
INSERT INTO erasure VALUES (<user ID>, unixepoch(), NULL, 1);
```

#### After restoring a backup

The restored file has the data of those who erased it since. It doesn't have their rows in `erasure`, which is how to tell
them from those who erased theirs before. **Before starting the bot with the restored file:**

1. Get a newer copy as `/data/newer.db`. The best is the file being replaced, if it can still be read:
   `sqlite3 <old file> "VACUUM INTO '/data/newer.db'"`. Otherwise take the latest backup. Erasures since then are lost, and
   the policy says that this can happen.
2. Mark what is missing, in the restored file:

   ```sql
   ATTACH '/data/newer.db' AS newer;
   INSERT OR IGNORE INTO erasure SELECT user_id, erased_at, dm_channel_id, 1 FROM newer.erasure;
   ```

3. Start the bot. It erases the marked users' data as it opens the file, before any command can read it, and sets `redo` back
   to 0.
4. Delete `newer.db`.

A backup from before the bot had `/erase-my-data` has no table `erasure`. Create it first, as `.schema erasure` shows it in
`newer.db`.

### Pinned posts

If somebody pins a message that a command posted in public, the store keeps what it is. Pinned
setlists are then kept up to date: see "Updating them".

| Table | Columns |
|---|---|
| `post` | `id`, `command`, `parameters` (JSON), `channel_id`, `guild_id` (0 in a DM) |
| `post_message` | `message_id`, `post_id`, `number` (from 1), `pinned`, `content_hash` (of what was last sent, or null) |

- `post_publicly()` sends a command's messages and remembers them in `recent_posts`, **in memory**. Discord
  sends `CHANNEL_PINS_UPDATE` for a pin or unpin, which only names the channel. `context::check_pins()` then asks for
  the channel's pins, and `set_pins()` stores the pinned posts with all their messages.
- So a post from before the last restart isn't recognized, unless it was pinned before.
- **An empty list of pins may be a lie:** Discord sends that, and no error, to a bot without Read Message History.
  `check_pins()` believes it only if it may get one of the messages it took for pinned.
- Not `MESSAGE_UPDATE`, which has the message: it comes for every edit in every server, and D++ logs a warning for each
  without the intent for message content.
- `post.id` is the ID of the first message the post had when it was stored. It stays when that message is deleted.
- Unpinning keeps the rows, so that the post is recognized if it is pinned again. Deleting its last message removes it.
- The parameters have to be enough to write the post again: what was found, not what the user typed.

- **`pinned` can be wrong.** Pins, unpins and deletions while the bot is down are missed.
- There are no such events where the bot isn't a member, nor with `public_key` set, which means no gateway.

#### Updating them

`context::update_pins()` runs at startup, which is when there is new data, and every hour, for what changes with time:
the spoiler cover goes 36 hours after the last show. It has the command write each pinned post again, with
`iface_command::render_post()`, and edits the messages whose hash isn't the stored one. **If nothing has changed, it asks
Discord nothing**, so running it often costs nothing.

- Only `/setlist`, `/setlistlast` and `/setlistmodules` have a `render_post()`. Another command only has to override it. The same data must
  give exactly what the command posts, or every pin gets an edit; and nothing in it may change by the hour, such as the
  days remaining in `/nextlive`.
- **A change to the layout, or to the JSON that D++ makes, edits every pinned setlist once.** So does the first start
  with the column `content_hash`, for posts stored before.
- All messages of a post are compared, not only the pinned ones: a line more in one can move another to the next.
- **A setlist can outgrow its messages**, and another can't be put between those that are there. The last one then ends
  with a link to the setlist on mikutime.link, whose anchors are the names of the enumerators of `ConcertTour`.
- A message that is gone (404) is erased. An edit that is refused otherwise (4xx) isn't tried again until the content
  changes or the bot restarts. After any other failure, the next hour's run tries again.
- A message that was unpinned while the bot was down may still be edited.

### Backup

Nightly, with restic, set up on 2026-12-26 in the repository `mksystem`: `39music/notes/backups.md` there has the
account and how to restore.

Restic doesn't read the live file: with WAL, the data is spread over two. A one-shot container, `songbot-dump`, makes a
consistent copy with `VACUUM INTO` while the bot keeps running, drops the table `setting_change` from it, and checks it.
The bot makes that table again when it opens a restored file. The table `erasure` has to stay in the copy: "After
restoring a backup" says what for. If that fails, so does the backup, and
an alert follows. The container uses the bot's own image, so **`songbot-runtime` has to keep the `sqlite3` command**, and
the database has to stay at `/data/songbot.db`.

### Metrics

All with the prefix `songbot_db_`, in the module `db_metrics`. The store takes a `db_observer`, which is told about every
operation; `db_metrics` is the bot's.

| Metric | Type | From |
|---|---|---|
| `operations_total{op,result}`, result = value, error, stopped | counter | observer |
| `errors_total{code}`, SQLite's primary code, or `other` | counter | observer |
| `queue_wait_seconds`, `execute_seconds{op}` | histogram | observer |
| `oldest_operation_age_seconds`; the only one that shows a hung query | gauge | 5-second timer |
| `file_bytes{file="main"\|"wal"}` | gauge | 5-second timer |
| `settings{scope}`, `owners{scope}` | gauge | a query every 5 minutes |
| `quick_check_ok`, `quick_check_timestamp_seconds` | gauge | a query at startup and every day |

- **If the database can't be opened, there are none of them**, rather than zeros that look healthy.
- A new operation has to be in `store_operations` (`src/settings.cppm`), or `settings.cpp` doesn't compile. That is how
  its counters are there from the start.
- If a check can't be finished, the result of the last one stays and its timestamp gets old. The error is counted.
- No SQL during a scrape, and no `prometheus::Collectable` of our own: it would run on prometheus-cpp's HTTP
  threads, block every scrape if the database hangs, and could outlive the store.
- Look each metric up once, at startup: `Family::Add` takes a lock that scrapes hold too.
- Never use an ID or a free-form key as a label.
- **Alerts:** the oldest operation is over 30 s old; any `CORRUPT`, `NOTADB`, `FULL`, `IOERR` or `READONLY`; the
  check failed or is over two days old; the WAL stays above 64 MB for 30 minutes; the bot runs without its database.
  They are the `SongbotDatabase*` rules in the repository `mksystem`, `luka/etc/prometheus/rules/39music.yml`. Change
  them with the names here.
