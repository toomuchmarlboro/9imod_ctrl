# net_server

Files: `firmware/main/net_server.h`, `firmware/main/net_server.c`

## Purpose

A single FreeRTOS task (meant to be pinned to core1) that runs a TCP
server on port 3333, accepts one client at a time, parses fin commands
from it, and streams fin status back at 10 Hz. This is the sole network
entry point into `fin_state`.

## Wire protocol

One command per line (`\n` or `\r` terminated), ASCII, case-sensitive:

```
ARM n       arm fin n (0-3); it snaps to its centre position
OFF n       disarm fin n, pulse goes to 0
A n deg     set fin n's target angle, in degrees
V n dps     set fin n's slew speed, in degrees per second
T n deg     set fin n's trim offset, in degrees
PING        no-op that still counts as a live link
```

Any line that doesn't match one of these (including a blank line, or
noise) is ignored and does **not** reset the link-quiet timer — only a
recognized command or `PING` does. See `fin_state.md` for what happens
when the link goes quiet.

Status, sent every 100 ms while a client is connected:

```
S,n,armed,target_deg,current_deg,pulse_us;S,n,...;...\n
```

One such group per fin (4 total), `;`-joined, single line, `\n`
terminated. `armed` is `0` or `1`; angles are one decimal place; `pulse_us`
is an integer.

## Task structure

`net_server_task()`:
1. Opens a TCP listening socket on `NET_SERVER_PORT` (3333), binds
   `INADDR_ANY`, listens with a backlog of 1 (one client at a time by
   design — this is a single-operator control link, not a public
   service).
2. Loops forever: `accept()`s a client, calls `serve_client()`, closes
   the socket when the client disconnects or errors, then goes back to
   `accept()`.

`serve_client(int sock)`:
1. Sets a 20 ms receive timeout on the socket (`SO_RCVTIMEO`), so a
   silent client doesn't block the status-sending side of the loop.
2. Loops: tries to `recv()` (timing out is normal and expected, not an
   error); feeds any received bytes through the same line-buffering
   (`feed()`) and command dispatch (`handle_line()`) logic the old
   single-fin UART version used, just now calling `fin_state` setters
   instead of touching global variables directly.
3. Every 100 ms (independent of whether new data arrived), builds and
   sends one status line via `fin_status_line()` (see `fin_state.md`).
4. Exits the loop (and the function) on a closed connection (`recv`
   returns 0) or a real socket error (anything other than
   `EAGAIN`/`EWOULDBLOCK`), letting the outer loop accept the next
   client.

## Why single-client, not multiplexed

This firmware controls one physical rig from one operator console; a
listen backlog of 1 and no `select()`/multi-socket handling keeps the
task simple. If multiple simultaneous controllers are ever needed, this
is the file to extend (e.g. with `select()` over an array of client
sockets), not `fin_state` or `servo_pwm`.
