#!/usr/bin/env python3
"""Fake Discord for D++: REST gateway/bot plus a gateway websocket, over TLS on one port.

Runs inside the network namespace run.sh builds, where discord.com and the
gateway names resolve to 127.0.0.1 and D++ trusts the fixture CA. Every
connection and frame is logged with a timestamp, so the log lines up against
the client's.

Behaviour knobs (all per gateway connection, counted from that connection's start):

  --hb-interval MS     heartbeat_interval sent in HELLO
  --ack-for S          ACK heartbeats for S seconds, then stop (-1: always ACK)
  --after-ack MODE     what to do once ACKs stop:
                         silent    keep the TCP+TLS session open, read and drop
                         freeze    stop reading entirely (socket buffers fill)
                         close     TLS close_notify, then FIN
                         eof       FIN with no close_notify (a truncated TLS stream)
                         rst       abort: RST, no close_notify
  --reconnect-at S     send op 7 RECONNECT at S seconds (-1: never)
  --close-notify-at S  at S seconds send a TLS close_notify on the write side
                       only: no FIN, the connection stays open and is still
                       read. ACKing is unaffected (with the default --ack-for
                       -1, every heartbeat that arrives is answered until the
                       close). Heartbeats that arrive after it are logged; TLS
                       forbids writing after close_notify, so they cannot be
                       ACKed. Raw TCP bytes received after it are counted.
  --resume MODE        answer RESUME with: resumed | invalid
  --apply-to N         apply --ack-for/--reconnect-at/--close-notify-at only
                       to the first N gateway connections; later ones always
                       ACK (-1: all)
  --burst K            with each ACK, first send K dispatch frames
                       (t=FIXTURE_BURST), each its own TLS record, then the
                       ACK, all written before one drain so they leave as one
                       flight. Each carries n and sent (epoch seconds); D++
                       logs it as "Unhandled event" when it parses it.
  --burst-bytes B      pad each burst frame's payload to about B bytes
"""

import argparse
import asyncio
import base64
import hashlib
import json
import os
import socket
import ssl
import struct
import sys
import time
import zlib

GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def log(msg):
    t = time.time()
    stamp = time.strftime("%H:%M:%S", time.localtime(t)) + f".{int(t * 1000) % 1000:03d}"
    print(f"{stamp} SERVER {msg}", flush=True)


async def read_http_head(reader):
    head = await reader.readuntil(b"\r\n\r\n")
    lines = head.decode("latin-1").split("\r\n")
    request_line = lines[0]
    headers = {}
    for line in lines[1:]:
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()
    return request_line, headers


async def read_frame(reader):
    b0, b1 = await reader.readexactly(2)
    opcode = b0 & 0x0F
    masked = b1 & 0x80
    length = b1 & 0x7F
    if length == 126:
        (length,) = struct.unpack(">H", await reader.readexactly(2))
    elif length == 127:
        (length,) = struct.unpack(">Q", await reader.readexactly(8))
    mask = await reader.readexactly(4) if masked else b"\0\0\0\0"
    payload = bytearray(await reader.readexactly(length))
    for i in range(length):
        payload[i] ^= mask[i % 4]
    return opcode, bytes(payload)


def frame(opcode, payload):
    n = len(payload)
    if n < 126:
        head = struct.pack(">BB", 0x80 | opcode, n)
    elif n < 65536:
        head = struct.pack(">BBH", 0x80 | opcode, 126, n)
    else:
        head = struct.pack(">BBQ", 0x80 | opcode, 127, n)
    return head + payload


class Gateway:
    conn_count = 0
    session_count = 0
    burst_count = 0

    def __init__(self, args, reader, writer, zlib_stream=False):
        # compress=zlib-stream: one deflate stream per connection, each
        # message a binary frame ending in a sync flush, as Discord sends
        self.deflate = zlib.compressobj() if zlib_stream else None
        Gateway.conn_count += 1
        self.n = Gateway.conn_count
        self.args = args
        self.reader = reader
        self.writer = writer
        self.seq = 0
        self.start = time.monotonic()
        affected = args.apply_to < 0 or self.n <= args.apply_to
        self.ack_for = args.ack_for if affected else -1
        self.reconnect_at = args.reconnect_at if affected else -1
        self.reconnect_sent = False
        self.close_notify_at = args.close_notify_at if affected else -1
        self.close_notify_sent = False
        self.raw_in_after_close = 0

    def age(self):
        return time.monotonic() - self.start

    def acking(self):
        return self.ack_for < 0 or self.age() < self.ack_for

    def tag(self):
        return f"[gw#{self.n} +{self.age():6.1f}s]"

    def out(self, data):
        if self.deflate is None:
            return frame(0x1, data)
        return frame(0x2, self.deflate.compress(data) + self.deflate.flush(zlib.Z_SYNC_FLUSH))

    async def send(self, obj):
        if obj.get("op") == 0:
            self.seq += 1
            obj["s"] = self.seq
        data = json.dumps(obj).encode()
        log(f"{self.tag()} -> {data[:160].decode()}")
        self.writer.write(self.out(data))
        await self.writer.drain()

    def send_close_notify(self):
        """Close the TLS write side only: send close_notify, no FIN, keep reading.

        asyncio has no public half-close for TLS, so this reaches into
        asyncio.sslproto.SSLProtocol (CPython 3.11+). It also stops asyncio
        from shutting the transport down (and sending a FIN) when the client's
        own close_notify arrives, and counts every raw TCP byte that arrives
        from then on, below the TLS layer.
        """
        proto = self.writer.transport._ssl_protocol
        try:
            proto._sslobj.unwrap()
        except ssl.SSLWantReadError:
            pass
        proto._process_outgoing()
        self.close_notify_sent = True

        # Once our close_notify is out, OpenSSL reports the client's as a
        # raised SSLZeroReturnError rather than an empty read, which asyncio
        # treats as fatal and answers with a FIN. Report it once and present
        # it as "no data yet" instead, so the TCP connection stays open.
        sslobj = proto._sslobj
        raw_read = sslobj.read
        seen = []
        def read_past_close_notify(*args):
            try:
                return raw_read(*args)
            except ssl.SSLZeroReturnError:
                if not seen:
                    seen.append(True)
                    log(f"{self.tag()} <- client close_notify; TCP left open, still reading")
                raise ssl.SSLWantReadError()
        sslobj.read = read_past_close_notify
        proto._call_eof_received = lambda: None
        proto._start_shutdown = lambda: None

        raw_updated = proto.buffer_updated
        def counting_buffer_updated(nbytes):
            self.raw_in_after_close += nbytes
            log(f"{self.tag()} <- {nbytes} raw TCP bytes after our close_notify"
                f" ({self.raw_in_after_close} total)")
            raw_updated(nbytes)
        proto.buffer_updated = counting_buffer_updated
        log(f"{self.tag()} -> TLS close_notify, write side only: no FIN, still reading;"
            " a heartbeat that arrives now cannot be ACKed (TLS forbids writing after close_notify)")

    async def run(self):
        await self.send({"op": 10, "d": {"heartbeat_interval": self.args.hb_interval}})
        stopped_logged = False
        while True:
            if not self.acking():
                mode = self.args.after_ack
                if not stopped_logged:
                    log(f"{self.tag()} ACKs stop now; mode={mode}")
                    stopped_logged = True
                if mode == "close":
                    self.writer.close()
                    return
                if mode == "eof":
                    # Shut the raw socket under the TLS layer, so no close_notify
                    self.writer.get_extra_info("socket").shutdown(socket.SHUT_WR)
                    await asyncio.sleep(3600 * 24)
                    return
                if mode == "rst":
                    self.writer.transport.abort()
                    return
                if mode == "freeze":
                    await asyncio.sleep(3600 * 24)
                    return
            if self.close_notify_at >= 0 and not self.close_notify_sent and self.age() >= self.close_notify_at:
                self.send_close_notify()
            if self.reconnect_at >= 0 and not self.reconnect_sent and self.age() >= self.reconnect_at:
                self.reconnect_sent = True
                await self.send({"op": 7, "d": None})
            try:
                opcode, payload = await asyncio.wait_for(read_frame(self.reader), timeout=0.5)
            except asyncio.TimeoutError:
                continue
            if opcode == 0x8:
                log(f"{self.tag()} <- CLOSE {payload[:2].hex()}")
                self.writer.close()
                return
            if opcode == 0x9:
                if self.close_notify_sent:
                    log(f"{self.tag()} <- websocket ping after our close_notify, cannot pong")
                elif self.acking():
                    self.writer.write(frame(0xA, payload))
                continue
            if opcode == 0xA:
                continue
            msg = json.loads(payload)
            op = msg.get("op")
            if op == 1:
                if self.close_notify_sent:
                    log(f"{self.tag()} <- heartbeat d={msg.get('d')} after our close_notify, cannot ACK")
                elif self.acking():
                    for _ in range(self.args.burst):
                        Gateway.burst_count += 1
                        self.seq += 1
                        body = {"op": 0, "t": "FIXTURE_BURST", "s": self.seq,
                                "d": {"n": Gateway.burst_count, "sent": round(time.time(), 6)}}
                        pad = self.args.burst_bytes - len(json.dumps(body))
                        if pad > 0:
                            body["d"]["pad"] = "x" * pad
                        self.writer.write(self.out(json.dumps(body).encode()))
                    log(f"{self.tag()} <- heartbeat d={msg.get('d')}, ACK"
                        + (f" after burst of {self.args.burst} (last n={Gateway.burst_count})" if self.args.burst else ""))
                    self.writer.write(self.out(b'{"op":11}'))
                    await self.writer.drain()
                else:
                    log(f"{self.tag()} <- heartbeat d={msg.get('d')}, dropped")
            elif op == 2:
                Gateway.session_count += 1
                sid = f"fixture-session-{Gateway.session_count}"
                log(f"{self.tag()} <- IDENTIFY, READY as {sid}")
                await self.send({"op": 0, "t": "READY", "d": {
                    "v": 10,
                    "user": {"id": "1", "username": "fixture", "discriminator": "0", "bot": True},
                    "guilds": [],
                    "session_id": sid,
                    "resume_gateway_url": "wss://gateway-resume.discord.gg",
                    "shard": [0, 1],
                    "application": {"id": "1", "flags": 0},
                }})
            elif op == 6:
                d = msg.get("d", {})
                log(f"{self.tag()} <- RESUME {d.get('session_id')} seq={d.get('seq')}")
                if self.args.resume == "resumed":
                    self.seq = d.get("seq", 0)
                    await self.send({"op": 0, "t": "RESUMED", "d": {}})
                else:
                    await self.send({"op": 9, "d": False})
            else:
                log(f"{self.tag()} <- op {op}: {payload[:120].decode(errors='replace')}")


async def handle(args, reader, writer):
    peer = writer.get_extra_info("peername")
    try:
        request_line, headers = await read_http_head(reader)
    except (asyncio.IncompleteReadError, ConnectionError, ssl.SSLError) as e:
        log(f"{peer} dropped before a request: {e!r}")
        return
    host = headers.get("host", "")
    log(f"{peer} {request_line} Host={host}")
    if headers.get("upgrade", "").lower() == "websocket":
        accept = base64.b64encode(hashlib.sha1((headers["sec-websocket-key"] + GUID).encode()).digest()).decode()
        writer.write(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      f"Sec-WebSocket-Accept: {accept}\r\n\r\n").encode())
        await writer.drain()
        gw = Gateway(args, reader, writer, zlib_stream="compress=zlib-stream" in request_line)
        try:
            await gw.run()
        except (asyncio.IncompleteReadError, ConnectionError, ssl.SSLError) as e:
            log(f"{gw.tag()} connection ended: {e!r}")
        return
    if "/gateway/bot" in request_line:
        body = json.dumps({"url": "wss://gateway.discord.gg", "shards": 1, "session_start_limit": {
            "total": 1000, "remaining": 1000, "reset_after": 0, "max_concurrency": 1}}).encode()
        status = "200 OK"
    else:
        body = b'{"message":"fixture: not implemented","code":0}'
        status = "404 Not Found"
    writer.write((f"HTTP/1.1 {status}\r\nContent-Type: application/json\r\nContent-Length: {len(body)}\r\n"
                  "Connection: close\r\n\r\n").encode() + body)
    await writer.drain()
    writer.close()


async def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--cert", required=True)
    p.add_argument("--key", required=True)
    p.add_argument("--port", type=int, default=443)
    p.add_argument("--hb-interval", type=int, default=41250)
    p.add_argument("--ack-for", type=float, default=-1)
    p.add_argument("--after-ack", choices=["silent", "freeze", "close", "eof", "rst"], default="silent")
    p.add_argument("--reconnect-at", type=float, default=-1)
    p.add_argument("--close-notify-at", type=float, default=-1)
    p.add_argument("--resume", choices=["resumed", "invalid"], default="resumed")
    p.add_argument("--apply-to", type=int, default=-1)
    p.add_argument("--burst", type=int, default=0)
    p.add_argument("--burst-bytes", type=int, default=0)
    args = p.parse_args()

    ctx = ssl.create_default_context(ssl.Purpose.CLIENT_AUTH)
    ctx.load_cert_chain(args.cert, args.key)
    server = await asyncio.start_server(lambda r, w: handle(args, r, w), "127.0.0.1", args.port, ssl=ctx)
    log(f"listening on 127.0.0.1:{args.port} pid={os.getpid()} {vars(args)}")
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        sys.exit(0)
