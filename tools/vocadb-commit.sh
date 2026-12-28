#!/bin/bash
# Commit the scraped VocaDB data and costume pictures, and push them to a branch. For vocadb-data.yml.
#
# Usage: PUSH_URL=... tools/vocadb-commit.sh BRANCH
#
# Run it from a clone of BRANCH, which may be shallow. Exits 0 without a
# commit when there is nothing new, and when the branch no longer exists.
set -euo pipefail

branch=$1
: "${PUSH_URL:?}"
ref=refs/heads/$branch

export GIT_AUTHOR_NAME='vocadb-data[bot]' GIT_AUTHOR_EMAIL='vocadb-data[bot]@git.miku'
export GIT_COMMITTER_NAME=$GIT_AUTHOR_NAME GIT_COMMITTER_EMAIL=$GIT_AUTHOR_EMAIL

# A failed picture download leaves its .tmp behind
find res -name '*.tmp' -delete

# res/localvoid is lvchart_update.yml's
git add -- res/json ':(glob)res/song_pic_*' ':(glob)res/release_event_pic_*' \
  ':(glob)res/costume_pic_*' src/gen
if git diff --cached --quiet; then
  echo "Nothing new to commit"
  exit 0
fi

message=$(mktemp)
trap 'rm -f "$message"' EXIT
git diff --cached --name-only --diff-filter=A -z -- res/json | python3 -c '
import json, sys

names = []
for path in filter(None, sys.stdin.read().split("\0")):
    with open(path, encoding="utf-8") as f:
        name = json.load(f)["name"]
    # Anyone can edit a name on VocaDB: keep it to one line, and keep out the
    # [markers] that CI looks for in commit messages.
    names.append(" ".join(name.split()).replace("[", "(").replace("]", ")"))

subject = "VocaDB data for " + ", ".join(names)
if not names:
    print("VocaDB data update")
elif len(names) <= 5 and len(subject) <= 100:
    print(subject)
else:
    print(f"VocaDB data for {len(names)} new entries\n")
    print("\n".join(f"- {name}" for name in names))
' > "$message"

base=$(git rev-parse HEAD)
git commit -q --cleanup=verbatim -F "$message"
git log -1 --stat --format='%h %an: %s'

for try in 1 2 3 4 5; do
  rc=0
  tip=$(git ls-remote --exit-code "$PUSH_URL" "$ref") || rc=$?
  if [ "$rc" -eq 2 ]; then
    echo "$branch is gone, so there is nothing to push to"
    exit 0
  elif [ "$rc" -ne 0 ]; then
    echo "Could not read $branch (try $try)"
    sleep "${RETRY_DELAY:-5}"
    continue
  fi
  tip=${tip%%[[:space:]]*}

  if [ "$tip" != "$base" ]; then
    echo "$branch moved to $tip"
    git fetch -q "$PUSH_URL" "$ref"
    tip=$(git rev-parse FETCH_HEAD)
    if ! git merge-base --is-ancestor "$base" "$tip"; then
      echo "$branch was rewritten, so this data may not match it any more. Not pushing." >&2
      exit 1
    fi
    if ! git rebase -q --onto "$tip" "$base"; then
      git rebase --abort
      echo "The data does not apply on top of $branch. Not pushing." >&2
      exit 1
    fi
    base=$tip
  fi

  # The lease makes this fail if the branch moved, or was deleted, since then
  if git push -q --force-with-lease="$ref:$tip" "$PUSH_URL" "HEAD:$ref"; then
    echo "Pushed $(git rev-parse --short HEAD) to $branch"
    exit 0
  fi
  echo "Push rejected (try $try)"
  sleep "${RETRY_DELAY:-5}"
done
echo "Gave up pushing to $branch" >&2
exit 1
