# Netplay

How the netplay works, for anyone reading or changing it. How to play is in `port/dist/PLAYING.md`.

## An example

One player hosts, the other joins with the host's code:

```
mvc2 --host
mvc2 --join 600010-302N4H-MASW94
```

1. The host asks a STUN server which address and port the internet sees for its game socket. That, and a random
   key new each time, make its code.
2. The joining side reads the address from the code and sends a hello: its settings, a public key, and a tag made
   with the code's key.
3. The host checks the tag and answers with a welcome and a cookie. It keeps nothing until a ready brings the
   cookie back, then sends go.
4. Both sides now share keys that only they have. Each game starts again from the same defaults, and every packet
   from then on is encrypted.

On a LAN, `--join lan` finds the host by broadcast, with no code. A host can also go through a relay
(`net_relay`), so that neither player sees the other's address.

## Where it lives

- `port/net/net_play.c`: the session, on [GekkoNet](https://github.com/HeatXD/GekkoNet) (in `port/ext/gekkonet`;
  `VERSION.txt` lists the local changes). The handshake, the two modes, the LAN search, the codes and the checks.
- `port/net/net_udp.c`: the UDP socket and LAN broadcasts.
- `port/net/net_code.c`: room codes and STUN messages, with no I/O (`test_net_code.c` tests and fuzzes them).
- `port/net/net_relay.c`: a host's packets through a relay. `port/relay/mvc2_relay.c` is the relay itself, and
  `net_relay.h` describes its protocol.
- `port/ext/monocypher`: [Monocypher](https://monocypher.org), for the keys and encryption.
- `port/naomi/naomi_state.c`, `state_undo.c`, `port/sys/state_watch.c`: saving and loading the game's state for
  rollback, and the checksum both sides compare.
- The front ends: `port/sdl/netplay.c` (Windows, Linux), `port/mister/mister_net.c` and `port/ctr/ctr_net.c` (the
  3DS, with its Netplay page in `ctr_netmenu.c`). Each fills in a `NET_FRONT`: its clock, the connecting screen,
  whether it can roll back, and its display's rate where that is fixed. The 3DS plays several sessions in a run:
  `net_close` lets one go, and the game is started again after it.

## Rollback and delay-based

| | Rollback | Delay-based |
|---|---|---|
| How | predicts the other side's input and puts frames right when it arrives | each frame waits for the other side's input |
| Delay | from the ping (`net_delay = auto`) | the same |
| State | saved each frame, only what changed | never saved |
| Checksum | every 16th frame | part of the state each frame, compared every 16th |

The two sides agree on the lower of their settings: if either can't roll back (a 3DS), both play delay-based. They
also need the same release (the game's code, `port/tools/game_id.py`) and the same game data.

The two sides play at the slower one's rate. A PC takes it; a MiSTer's or a 3DS's display runs at its own fixed
rate. Delay-based, a side whose fixed rate is faster than the agreed one holds its share of frames evenly: that
refresh shows the last frame again and no game frame runs. It plays a frame more of delay, as its frames meet the
other side's at any point. The 3DS holds no others and never runs a frame it doesn't show: ahead of the other
side, it waits for their input, which holds the frame as well. Its top screen runs at 59.83 Hz: against a PC,
which takes that rate, it holds none; against a MiSTer at the arcade's 59.01 Hz, about one in 73.

Both sides must run every frame the same way. So denormals are flushed to zero (as on the arcade's CPU), there are
no fused multiply-adds, and the checksum treats pointers the same way on every machine. The game's timers count
each frame at the rate both sides agreed, not at a side's own measured one; the arcade's load queue reads as the
PC's on every machine, and the Dreamcast's disc reads complete in the frame they are asked for.

## Safety

- Nothing from the network is loaded as state or handed to the game's code. A peer sends only checked handshake
  fields, inputs (masked to a player's buttons) and checksums. Saves are never sent.
- Over the internet, a hello must carry the code's key, and the host checks it first, so a scan learns nothing.
  A LAN or VPN join needs no key.
- The host keeps nothing for a hello, so faked hellos can't hold the game.
- Each run makes new X25519 keys. Every packet after the start is sealed with XChaCha20-Poly1305, and forged,
  damaged or repeated packets are dropped.
- No answer to a stranger is bigger than the question, and answers are rate-limited.
- If the two games ever differ, the match ends and says so. Long holds of the other side's input are counted and
  shown at the end.
- A session that doesn't start within a minute, or goes quiet for 10 seconds, ends.

## Finding each other

- **LAN:** the joining side broadcasts on the host's port (7000), and a host waiting for a player answers.
- **Code:** 18 characters holding the host's internet address, port and key. Most routers only let the joining
  side in once the host has sent to it, so the joining side shows a code of its own, which the host can enter.
- **Address:** `IP:PORT`, on a LAN or VPN, or over the internet to a forwarded port with `net_open = on`.
- **Relay:** `mvc2-relay` on any server gives each host a port of its own, which goes in the host's code, and
  passes packets both ways. It keeps nothing for a request until the host has shown its address is real, needs a
  secret for anything the host asks, and locks the port to the second player once they are in. Senders the host
  hasn't answered share one small rate and are the first to lose their place, so a flood can't swamp the host or
  push out the player it is talking to. It logs no addresses.

## Testing

Two copies on one machine:

```
mvc2 --host 7124
mvc2 --join 127.0.0.1:7124
```

- `MVC2_NET_LAG=ms,jitter,loss`: a bad line.
- `MVC2_NET_CUT=every,for`: a lag switch, sending nothing for `for` ms every `every` ms.
- `MVC2_NET_MODE=delay`: delay-based play.
- `MVC2_NET_DELAY_FIXED=1`: delay-based play's delay as set, not raised from the ping or for a faster display.
- `MVC2_NET_SUM_PARTS=N`: delay-based play's checksum hashes main RAM and the names in N parts, one a frame (256;
  set alike on both sides).
- `MVC2_STATE_SUMS=file`, `MVC2_STATE_SUMS_AT=frame`: the checksum's pieces written from that frame, four frames
  of them (in delay-based play each hashed whole; set alike on both sides), to find what differs after a desync.
  `build-pc/gen/arc/state_syms.txt` has the names.
- `MVC2_NET_FIXED=1` (PC): keeps in step as a front at a fixed rate must; with `MVC2_FPS=59.01`, a MiSTer's side.
- `MVC2_NET_SOCK_THREAD=1` (Linux; `MVC2_NET_SOCK_CPU=N` places it): the socket's sends and reads on a thread of
  their own. A send queues the sealed datagram and the thread sends the queue in order; it reads each datagram as
  it comes, into a queue the session's reads take from. GekkoNet stays on the game's thread. On by default on a
  New 3DS, on core 2 (`MVC2_NET_SOCK_THREAD=0` turns it off, `MVC2_NET_SOCK_CORE=N` places it,
  `MVC2_NET_SOCK_WAIT=ms` sets its wait for a send, 2): each soc:U call waits for the system's socket service.
  run.log's "the socket's calls a frame" line counts them.
- `MVC2_NET_STRESS=N`: each frame rolled back N frames and run again, with the checksums compared.
- `MVC2_NET_TEST_DESYNC=frame`: this side alone holds left for 30 frames from there, to check that the match ends.
- `MVC2_NET_RELAY=ip:port`: host through a relay.
- `MVC2_NET_LOG=file`: each side's checksums, to compare.

On the 3DS (`env.txt`, in Azahar or on the console; Azahar's sockets are the PC's, so `127.0.0.1` reaches a PC
build beside it):

- `MVC2_NET=--host 7124` or `MVC2_NET=--join 127.0.0.1:7124`: a session from the start, as a command line's.
- `MVC2_PRESS=300:netplay` and `2000:leave`: the bottom screen's NETPLAY and LEAVE buttons at those frames.
- `MVC2_NET_MENU=down,down,a,wait,cancel,b`: the Netplay page's steps (up, down, left, right, a, b, cancel, wait),
  one at each screen it waits on; `MVC2_NET_TEXT=text` is what the keyboard gives; `MVC2_NET_SHOTS=1` saves each
  screen as `netmenu_N.bmp`.
- `MVC2_SHOT_BOTTOM=1`: the bottom screen saved with each shot, as `bottom_N.bmp`.
- `MVC2_NET_O3DS=1`: an Old 3DS tries anyway.

A test run (`MVC2_FRAMES`) keeps its own `MVC2_CLOCK`, not the session's: set it alike on both sides. It starts
the arcade when both versions are there; `MVC2_ROM=sdmc:/3ds/mvc2/no-arcade` makes it the Dreamcast's. Unthrottled,
Azahar's clock runs fast, so a minute's wait for the other side is a few seconds: start the PC side first. For
pacing, run it at real speed (`frame_limit=100`).
