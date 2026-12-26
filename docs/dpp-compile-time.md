# Why files that use D++ compile slowly

Researched 2026-12-25 with GCC 16.2.1-3.fc45, magic_enum 0.10.0 and songbot at e6a1913.

## Summary

`-freflection` triggers a performance bug in GCC 16. It makes everything that uses D++'s types compile
many times slower, with or without modules. `dpp.cppm`, the standard headers and the way D++ writes its
exports are not the cause.

songbot keeps `-freflection` anyway: it is a place to experiment with new C++, and reflection should stay
available. magic_enum uses it, and so does the settings store (`docs/settings-store.md`), whose table is a
reflected struct.

**Measure again after a GCC upgrade**, with the test at the end.

## Timings

Wall seconds, one compile at a time on an idle 32-core machine, without ccache. "Without" means that
everything, `std` and `dpp` included, was built without the flag.

| Compiling | With `-freflection` | Without |
|---|---|---|
| `dpp.cppm` | 105-110 | 10.3-11.5 |
| A file that imports `dpp` but uses nothing | 0.04 | 0.03 |
| A file that uses `dpp::snowflake` | 9.1 | 1.6 |
| A trivial `dpp::task<void>` coroutine | 27.2 | 2.0 |
| `co_await event.co_reply(...)` | 28 | 2.0 |
| `#include <dpp/dpp.h>`, no modules | 55-56 | 3.5-5.6 |
| `bot.cppm` | 27.5 | 4.1 |
| `freq_command.cpp` | 50.7 | 4.2 |
| `lvchart_command.cpp` | 53.7 | 4.8 |
| `producer_command.cpp` | 66-70 | 5.0 |
| **Full songbot build, in parallel** | **4:50** | **1:00** |

CPU time for the full build was 33:46 with the flag and 6:08 without.

- `import dpp;` itself is free. The first use of almost any declaration loads what it needs from the
  `.gcm`, which costs 1.2-1.6 s per file. The rest of the slow column is the bug.
- Compiles running side by side make it worse, but are not the main cause: `producer_command.cpp` took
  127 s in the full build, against 66-70 s alone.
- Of the 10.3 s for `dpp.cppm` without the flag, writing the module (82 MB) takes 6.1 s, parsing 2.8 s and
  code generation 0.2 s.

## Cause

With `-freflection`, GCC asks of nearly every expression whether its type is consteval-only. To answer, it
walks the type's members, pointers and function signatures recursively (`consteval_only_p_walker` in
`gcc/cp/reflect.cc`).

GCC 16 caches the answers (PR 125179), but not when the walk meets an incomplete type. Most D++ types
lead to `dpp::cluster` with its roughly 70 event routers, and from there to 716 distinct incomplete types:
`std::function`'s internal `_Undefined_class`, `awaitable<T>` that nothing instantiated, map nodes and
pimpls. So GCC repeats the walk again and again.

The evidence:

- All 8 stack samples taken from a running compile were in that function.
- An instrumented GCC 16.2.0 counted 806,000 checks for `dpp.h` alone. 45,600 could not be cached, and
  they led to 35 million class visits.
- An experimental compiler that also cached those answers built `dpp.cppm` in 12.9 s with reflection on.

GCC's development branch has replaced the walk with a check on values, so GCC 17 probably doesn't have the
problem. That comes from reading its code, not from a test. PR 124925 is also related. Whether this
remaining case has been reported is unknown.

## What doesn't help

- **`import std` in D++.** A prototype behind a `#define` worked, but `nlohmann/json.hpp` still includes the
  standard headers, so it gained nothing. With JSON as a module too, `dpp.cppm` took 8.7 s instead of
  about 10.5 s without reflection, and 107 s with it. Files that import `dpp` gained next to nothing. It
  touched 72 files.
- **`-fmodule-only`,** to skip `dpp.cppm`'s object file. The saving is lost in the noise, because code
  generation takes about 0.2 s. The object is also needed: it defines the module's initializer
  (`_ZGIW3dpp`), which importers call and the static D++ library doesn't have.
- **A header unit instead of the module.** No gain: 9.4 s to build and 1.6-1.8 s per importer, without
  reflection.
- **Changing D++'s types.** Completing the pimpls and `_Undefined_class` only brought `dpp.h` from 55.8 s to
  about 48.5 s. Hundreds of templates that nothing instantiated remain.

## If the build time matters more one day

Remove `-freflection` and `-DMAGIC_ENUM_REQUIRE_STD_REFLECTION` from the root `meson.build`. In a test build
without them all 5 tests passed and the JSON export was identical, enum names included.

- magic_enum falls back to parsing `__PRETTY_FUNCTION__`, which only handles enum values in a limited range.
  songbot's current enums fit.
- `import std` no longer provides `<meta>`.
- The settings store no longer compiles: `settings_db.cpp` would have to list its columns.
- It is all or nothing. A `dpp` module built without the flag can't be imported by files built with it:
  GCC reports conflicting imported declarations.

## The test

```bash
echo '#include <dpp/dpp.h>' > t.cpp
F='-std=c++26 -O2 -D_GLIBCXX_ASSERTIONS=1 -DDPP_USE_EXTERNAL_JSON -c t.cpp -o /dev/null'
export CCACHE_DISABLE=1
time g++ $F
time g++ $F -freflection
```

When the two times are close, the bug is gone.
