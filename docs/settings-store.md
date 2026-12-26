# The settings store

Settings of Discord users and servers, in an SQLite file, for commands to `co_await`. Added 2026-12-26.

The same file has the pinned posts, the only thing the bot stores so far. No command has settings yet. See "In the bot"
before using it in one.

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
| `posts` | What a post is, and `recent_posts`, the bot's memory of them. Knows neither D++ nor SQLite |
| `settings_db` | The tables and the queries. The only code that sees sqlite_orm, whose module is private to its library |
| `db_worker` | Runs functions one at a time on one thread. Knows neither D++, SQLite nor Prometheus. The code is in `db_worker.inl` |
| `async` | The names from `std::execution` that the others use, until libstdc++ has them |
| `dpp_sender` | `as_task()`, which makes a `dpp::task` of a sender |

**Another query** goes in `settings_db` as an ordinary blocking function, and in `settings_store` as a `co_`
function that passes it to `worker.run("name", checked([...] { ... }))`. The name is for metrics and isn't
copied, so use a literal. Capture arguments by value.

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
- An older songbot refuses a file that a newer one added a column to, so a rollback would need the backup.
- **sqlite_orm does not notice a changed type.** Don't change one, nor the numbers of `setting_scope`.
- **`insert(object)` leaves out the primary key.** Use `replace()`, or SQLite picks the ID.
- IDs are stored as `int64`. They come back intact, but SQLite sees those above 2^63 as negative.

## Tests

`test/db_worker.cpp`, `test/db_worker_stdexec.cpp`, `test/settings_db.cpp`, `test/settings.cpp` and
`test/posts.cpp`. Await with the `wait()` in `test/settings.cpp` and not `dpp::task::sync_wait()`, which can miss its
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

### Pinned posts

If somebody pins a message that a command posted in public, the store keeps what it is. The bot only records this so
far. It is meant for editing those messages at startup, when a setlist has grown.

| Table | Columns |
|---|---|
| `post` | `id`, `command`, `parameters` (JSON), `channel_id`, `guild_id` (0 in a DM) |
| `post_message` | `message_id`, `post_id`, `number` (from 1), `pinned` |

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

For whoever writes the editing:

- **`pinned` can be wrong.** Pins, unpins and deletions while the bot is down are missed. `check_pins()` for each
  channel with a post would catch up with the first two. Erase messages that turn out to be gone (404).
- **A setlist can outgrow its messages.** Another one can't be put between those that are there.
- There are no such events where the bot isn't a member, nor with `public_key` set, which means no gateway.

### Backup

Not set up yet.

Don't back up the live file: with WAL, the data is spread over two. Before restic runs, a one-shot container with
the volume makes a consistent copy, for which the bot can keep running:

```bash
rm -f /data/backup/songbot.db.tmp
sqlite3 /data/songbot.db "VACUUM INTO '/data/backup/songbot.db.tmp'"
test "$(sqlite3 /data/backup/songbot.db.tmp 'PRAGMA integrity_check')" = ok
mv /data/backup/songbot.db.tmp /data/backup/songbot.db
```

Restic then backs up only `/data/backup`. Its unit should have `Requires=` and `After=` on this one, so that a failed
copy stops the backup and the alert for missing backups fires. Try a restore.

### Metrics

Not written yet.

All with the prefix `songbot_db_`. The store takes a `db_observer`, which is told about every operation.

| Metric | Type | From |
|---|---|---|
| `operations_total{op,result}`, result = value, error, stopped | counter | observer |
| `errors_total{code}`, SQLite's primary code | counter | observer |
| `queue_wait_seconds`, `execute_seconds{op}` | histogram | observer |
| `oldest_operation_age_seconds`; the only one that shows a hung query | gauge | 5-second timer |
| `file_bytes{file="main"\|"wal"}` | gauge | 5-second timer |
| `settings{scope}`, `owners{scope}` | gauge | a query every few minutes |
| `quick_check_ok`, `quick_check_timestamp_seconds` | gauge | a daily query |

- The timer is the one that calls `context::update_connection_metrics()`.
- No SQL during a scrape, and no `prometheus::Collectable` of our own: it would run on prometheus-cpp's HTTP
  threads, block every scrape if the database hangs, and could outlive the store.
- Look each metric up once, at startup: `Family::Add` takes a lock that scrapes hold too.
- Never use an ID or a free-form key as a label.
- **Alerts:** the oldest operation is over 30 s old; any `CORRUPT`, `NOTADB`, `FULL`, `IOERR` or `READONLY`; the
  check failed or is over two days old; the WAL stays above 64 MB for 30 minutes.
