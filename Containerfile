FROM git.miku/talisein/songbot-sdk:latest AS builder

WORKDIR /scratch

# LAYERED SO A COMMIT THAT ONLY CHANGES CONCERT DATA REUSES EVERYTHING ELSE.
# Needs `buildah bud --layers` (docker-build.yml) and the runner's persistent
# image store.
#
# Stage one copies every file except the setlists and the show schedule, and
# builds everything it can. The placeholders fail to compile, and with them the
# few sources that import :setlists, while everything else, the bot's own
# sources included, builds and gets cached in this layer. `-k 0` lets it keep
# going; that keeps the target list from needing upkeep, at the cost of a
# deliberately "failing" ninja run. The grep shows only ninja's progress, not the
# errors, which are expected.
#
# They are a static_assert and not an #error because Meson preprocesses every
# source for its imports before compiling any of a target, and an #error would
# fail there: then nothing in a target that links concerts would build, the bot's
# own sources included. For the same reason each declares the module that the
# real file does, with the same imports.
#
# .git is excluded too, because every commit changes it (and locally so does
# any `git status`), and that would invalidate this layer every time. Only
# gen_version.py reads it, and version.hpp is regenerated on every build
# anyway, so .git arrives in stage two.
COPY --exclude=src/concerts-setlists.cpp --exclude=src/concerts-schedule.cpp --exclude=.git . .
RUN placeholder='static_assert(false, "placeholder: the real file is copied in a later layer");' && \
    printf '%s\n' 'module concerts:setlists;' 'import std;' 'import concerts;' 'import costumes;' "$placeholder" \
      > src/concerts-setlists.cpp && \
    printf '%s\n' 'module concerts;' 'import std;' "$placeholder" \
      > src/concerts-schedule.cpp && \
    meson-with-modules setup build --prefix /app -Dcpp_std=c++26 --buildtype=release && \
    (ninja -C build -k 0 2>&1 | grep --line-buffered '^\[' || true)

# Stage two. The touch makes the real files newer than everything in the
# cached build/ whatever mtime COPY gave them, so ninja rebuilds them and
# exactly what depends on them.
COPY .git/ .git/
COPY src/concerts-setlists.cpp src/concerts-schedule.cpp src/
RUN touch src/concerts-setlists.cpp src/concerts-schedule.cpp

ARG RUN_BENCHMARKS
# --skip-subprojects: only songbot's own targets belong in /app, whatever a
# wrap's meson.build installs.
RUN meson-with-modules compile -C build && meson-with-modules test -C build --suite songbot && meson-with-modules install -C build --skip-subprojects
RUN if [ -n "$RUN_BENCHMARKS" ]; then meson-with-modules test -C build --benchmark -v; fi

# The vocadb data library and the one with the pictures of costumes go in their
# own image layers (see below), so move them out of /app here, or the /app COPY
# would carry them a second time.
RUN mkdir -p /out/vocadb/app/lib64 /out/costumes/app/lib64 && \
    mv /app/lib64/libsongbot-vocadb.so* /out/vocadb/app/lib64/ && \
    mv /app/lib64/libsongbot-costumes.so* /out/costumes/app/lib64/

FROM git.miku/talisein/songbot-runtime:latest

# ~93 MB, and byte-identical unless vocadb or localvoid data changed, so the
# layer cache gives it the same digest: the push skips the blob and 39music's
# pull reports "already exists". Keep this COPY before the /app one.
COPY --from=builder /out/vocadb/ /
# The same for the 19 MB of pictures of costumes
COPY --from=builder /out/costumes/ /
COPY --from=builder /app /app

RUN echo "/app/lib64" > /etc/ld.so.conf.d/app.conf && ldconfig

ENTRYPOINT ["/app/bin/songbot"]
