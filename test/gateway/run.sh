#!/bin/bash
# Run the D++ gateway fixture: fake_discord.py and the client, inside a private
# user+network+mount namespace (no root, no real network), with discord.com and
# the gateway names pointed at 127.0.0.1 by a bind-mounted /etc/hosts and D++
# trusting a throwaway CA through SSL_CERT_FILE. D++ hard-codes port 443; root
# in the namespace may bind it.
#
#   test/gateway/run.sh SECONDS [fake_discord.py options...]
#
# DPP_SRC (default ~/git/DPP) and DPP_BUILD (default $DPP_SRC/build-fixture)
# name the D++ tree and its build; the client is rebuilt against them each run.
# OUT (default a new mktemp dir) receives server.log, client.log and
# merged.log, sorted by timestamp. CLIENT_WRAPPER, if set, is prefixed to the
# client command line unquoted, e.g.
#   CLIENT_WRAPPER="strace -f -tt -e trace=epoll_ctl,close -o /path/strace.log"
# LO_MTU sets loopback's MTU (e.g. 1280: TLS records then span several TCP
# segments) and NETEM, if set, is the argument list of a netem qdisc on lo,
# applied to both directions since both ends are on lo, e.g.
#   NETEM="delay 40ms 20ms distribution normal reorder 5% rate 2mbit"
# Both apply only inside the fixture's namespace.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
DPP_SRC=${DPP_SRC:-$HOME/git/DPP}
DPP_BUILD=${DPP_BUILD:-$DPP_SRC/build-fixture}
OUT=${OUT:-$(mktemp -d -t dpp-gateway-fixture.XXXXXX)}
mkdir -p "$OUT"
secs=${1:?usage: run.sh SECONDS [fake_discord.py options...]}
shift

if [ "${1:-}" = "--inside" ]; then
    shift
    mount --bind "$OUT/hosts" /etc/hosts
    ip link set lo up
    if [ -n "${LO_MTU:-}" ]; then
        ip link set lo mtu "$LO_MTU"
    fi
    if [ -n "${NETEM:-}" ]; then
        tc qdisc add dev lo root netem $NETEM
    fi
    echo "lo: $(ip -o link show lo | grep -o 'mtu [0-9]*')  qdisc: $(tc qdisc show dev lo)"
    python3 -u "$here/fake_discord.py" --cert "$OUT/server.crt" --key "$OUT/server.key" "$@" > "$OUT/server.log" 2>&1 &
    srv=$!
    for _ in $(seq 50); do
        grep -q listening "$OUT/server.log" && break
        sleep 0.1
    done
    grep -q listening "$OUT/server.log" || { echo "fake_discord.py did not start:"; cat "$OUT/server.log"; exit 1; }
    rc=0
    SSL_CERT_FILE="$OUT/ca.crt" ASAN_OPTIONS=detect_leaks=0:abort_on_error=0 \
        UBSAN_OPTIONS=print_stacktrace=1 LD_LIBRARY_PATH="$DPP_BUILD/library" \
        timeout -k 5 $((secs + 30)) ${CLIENT_WRAPPER:-} "$OUT/client" "$secs" > "$OUT/client.log" 2>&1 || rc=$?
    kill "$srv" 2> /dev/null || true
    echo "client exit status $rc"
    exit 0
fi

echo "fixture output in $OUT"

if [ ! -f "$OUT/ca.crt" ]; then
    openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -days 2 \
        -subj "/CN=dpp gateway fixture CA" -keyout "$OUT/ca.key" -out "$OUT/ca.crt" 2> /dev/null
    openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -subj "/CN=discord.com" \
        -keyout "$OUT/server.key" -out "$OUT/server.csr" 2> /dev/null
    printf 'subjectAltName=DNS:discord.com,DNS:gateway.discord.gg,DNS:gateway-resume.discord.gg\n' > "$OUT/san.ext"
    openssl x509 -req -in "$OUT/server.csr" -CA "$OUT/ca.crt" -CAkey "$OUT/ca.key" -CAcreateserial \
        -days 2 -extfile "$OUT/san.ext" -out "$OUT/server.crt" 2> /dev/null
fi
printf '127.0.0.1 localhost discord.com gateway.discord.gg gateway-resume.discord.gg\n' > "$OUT/hosts"

g++ -std=c++20 -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I "$DPP_SRC/include" "$here/client.cpp" -o "$OUT/client" \
    -L "$DPP_BUILD/library" -Wl,-rpath,"$DPP_BUILD/library" -ldpp

if git -C "$DPP_SRC" rev-parse --git-dir > /dev/null 2>&1; then
    echo "D++ tree: $(git -C "$DPP_SRC" describe --tags --always --dirty)"
    git -C "$DPP_SRC" --no-optional-locks diff --stat -- src/dpp/discordclient.cpp
else
    echo "D++ tree: $DPP_SRC, not a git checkout; library $(basename "$(readlink -f "$DPP_BUILD/library/libdpp.so")")"
fi

OUT=$OUT DPP_SRC=$DPP_SRC DPP_BUILD=$DPP_BUILD LO_MTU=${LO_MTU:-} NETEM=${NETEM:-} \
    unshare --map-root-user --net --mount "$0" "$secs" --inside "$@"

sort -s -k1,1 "$OUT/server.log" "$OUT/client.log" > "$OUT/merged.log"
echo "merged log: $OUT/merged.log ($(wc -l < "$OUT/merged.log") lines)"
grep -c 'Missed heartbeat ACK' "$OUT/client.log" | sed 's/^/Missed heartbeat ACK lines: /' || true
grep -E 'ERROR: (Address|Undefined|AddressSanitizer)|runtime error:|SUMMARY:' "$OUT/client.log" || echo "no sanitizer reports"
