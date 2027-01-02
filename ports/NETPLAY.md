# Netplay

Play someone else over the internet or on your own network. The easiest way is the online lobby, inside the game: you
see who's there, pick someone and play. It's free, and it's on Windows, Linux and the MiSTer.

A New 3DS or New 2DS XL plays with a code or on your own network instead ([3DS.md](3DS.md)). So can everyone else, with
no sign-in: see [Without the lobby](#without-the-lobby).

You both need the same version of the game, and the data for whichever one the host plays (arcade or Dreamcast).

- [Signing in](#signing-in)
- [The public lobby](#the-public-lobby)
- [Private lobbies](#private-lobbies)
- [Relay or direct?](#relay-or-direct)
- [During a match](#during-a-match)
- [Match results and your privacy](#match-results-and-your-privacy)
- [Without the lobby](#without-the-lobby)
- [How it works](#how-it-works), for anyone reading or changing the code

## Signing in

Press F1, go to **NETPLAY** and pick **Play online**. On the MiSTer, press F12 and look on the Netplay page.

<img src="docs/netplay/sign-in.png" width="560" alt="The sign-in screen, with a QR code and a code to type">

Scan the QR code with your phone, or open [decomp-lobby.com/link](https://decomp-lobby.com/link) and type the code. Sign
in with Google, or with a code we email you, then pick a player name. You only do this once on each device. The same
account works for Capcom vs. SNK 2.

Your sign-in is kept in `lobby.key` next to the game. Don't share that file.

## The public lobby

This is where you meet other players.

<img src="docs/netplay/lobby.png" width="560" alt="The lobby, with players hosting and idle, a live match, two pings beside each player, and your own settings below">

- **Hosting:** they're waiting for someone. Pick them and choose **Join**.
- **Idle:** they're here but not hosting. You can still **challenge** them.
- **Busy:** they don't want challenges right now.
- **Playing:** they're in a match.

Nobody about? Pick **Host a game** and go back to playing. You're told when someone wants to join, even with the F1 menu
open, or the test menu on the MiSTer.

The pings are guesses from where you both are: first through the relay, then direct in brackets. Green is good (up to 60 ms), yellow is playable (up to 120), and red will
feel laggy.

If a player is greyed out with a version number, your games don't match. Pick them to see which of you needs to update.

When someone wants to play, you decide:

<img src="docs/netplay/challenge.png" width="560" alt="SuperCable from Europe wants to play: play, not now, ignore this session, ignore forever">

If you pick **Not now**, they have to wait a bit before asking again. You can also ignore someone for this session or
forever, and undo it later from the list. Don't want challenges at all? Turn **Challenges** off.

The host's **Game type**, **Speed** and **Mode** are the ones you both play. Speed is **Turbo 1** unless the host picks
**Free**, which lets you pick the speed after your team, as usual. Mode is rollback or delay. Pick a player in the list
to see theirs before you join.

<img src="docs/netplay/join.png" width="560" alt="A host's box: hosting, arcade, Rematch, Turbo 1, rollback, and their pings, with Join picked">

With the game type on **Rematch**, the win screen asks you both for a rematch. Left and right move between yes and no,
and any attack button answers. If you both say yes, the next fight starts right away with the same teams on a new stage,
and both players' wins are counted. If one says no, or nobody answers in ten seconds, the game goes on as usual, with
the loser back in without pressing start. It's always free play. **Normal** is the game as it always was.

<img src="docs/netplay/rematch.png" width="560" alt="The win screen, asking both players for a rematch: yes or no, with the seconds left between them">

After a match, you're both back in the lobby.

## Private lobbies

A private lobby is just for you and your friends. Nobody else can see it.

<img src="docs/netplay/private-lobby.png" width="560" alt="A private lobby with one friend hosting and another idle, and its code and combo on the line above them">

1. In the lobby, pick **Private lobby**, then **Make one**.
2. Give your friends the code. On a PC, Ctrl+C copies it.
3. They pick **Private lobby** too, then **Enter a code**.
4. One of you picks **Host a game** and the other joins, as in the public lobby. The code stays on the line above the
   players, for anyone still to come.

If you made the lobby, you can also kick someone. Pick them in the list, then **Kick from lobby**. They can't come
back to that lobby, watch its matches or see its replays, except the ones they played in.

<img src="docs/netplay/kick.png" width="560" alt="A player's box in a private lobby you made, with Kick from lobby picked">

**No keyboard? Every code is also a combo.** Pick **Enter a combo** and do the eight moves with your stick and buttons.

<img src="docs/netplay/enter-combo.png" width="560" alt="Entering a friend's combo, with four of the eight moves done">

Up to 32 of you can be in there, and you stay in it between matches. It closes ten minutes after everyone has left, or
after two hours with no matches and nobody new.

## Relay or direct?

**Connection** in the lobby is how your matches connect.

- **Relay** is the normal setting. Your match goes through a relay server near you, so the other player never sees your IP
  address. It also works when a router would block you from connecting.
- **Direct** goes straight from you to them. You can each see the other's IP address, so only use it with people you
  trust.

**The relay usually adds only a few ms.** It's [Cloudflare's](https://developers.cloudflare.com/realtime/turn/), with
servers all over the world. What the games send each other is encrypted, so the relay can't read it. If one of you can't
reach it, you play through our own relay instead, which can be further away.

**When direct would be much faster,** you're offered it for that match alone, even when you're on Relay. Pick a player and
you'll see **Join direct** (or **Challenge direct**). They're told you chose direct, and pick **Play direct** or **Play
by relay**.

<img src="docs/netplay/direct.png" width="560" alt="A player's box, with their pings by relay and direct, offering Challenge and Challenge direct">

Direct is only used when you've **both** picked it. If one of you is on Relay, you both get the relay. If the relay is
ever down, you're both asked before connecting directly.

## During a match

<img src="docs/netplay/match.png" width="560" alt="A match, with both players' names and pings in the top corners">

In the top corners you see both names, your ping, **R** (how many frames rollback just had to guess) and **D** (your
input delay, in frames). There's no R in delay mode, as nothing is guessed. F3 shows more, less or nothing. On the
MiSTer, it's **On screen** on the Netplay page.

When the match starts, both press Start. If only one of you gets in, the other can press Start again to join as a
challenger.

If the other player seems to teleport, raise your own **Input delay** to Auto (prefer delay). It only changes your side.

To leave a match, press Escape. On the MiSTer, hold Start and Coin.

## Watching matches and replays

Matches being played show up in the lobby with a small TV beside them. Pick one and choose **Watch**. You
join at what's happening now, a few seconds behind the players, even if the match started a while ago. Up to 100 people
can watch the same match.

<img src="docs/netplay/lobby-live.png" width="560" alt="The lobby, with a match being played in the list beside a small TV">

<img src="docs/netplay/watching.png" width="560" alt="Watching a match, with both players' names at the top">

**Replays** in the lobby lists the latest finished matches. Pick one to watch it from the start, or press left and right
to start from a later game. The website has a watch link beside matches too.

<img src="docs/netplay/replays.png" width="560" alt="The replays page, with the latest finished matches and how long ago they were played">

- **Start** to pause, and again to carry on. A live match then jumps to what's happening now.
- **Left** to rewind 10 seconds, **Right** to skip 10 seconds. Hold either to go faster and faster.
- **An attack button with Left or Right** to move 30 seconds at a time.
- **Up** to show the time, and again to hide it.
- **Hold Start** to restart from the beginning.
- **Hold Down** to leave. You go back to the lobby you came from.
- **Mouse** (PC): while paused, click or drag the bar to go anywhere in the match. The wheel moves 10 seconds.

<img src="docs/netplay/paused.png" width="560" alt="A match paused, with the players' names, a bar at 0:25 of 0:39 and what each button does">

**Don't want to be watched?** Turn **Spectators** off in the lobby. A match can only be watched if both of you have it
on, and nobody who watches connects to you. If you're "Anonymous" on the website, you're anonymous to anyone watching.
In a private lobby, only the people in it can watch live, and only those who were there can watch the replay.

Replays aren't deleted after a while. New versions of the game play the old ones. A replay from a newer version than
yours needs you to update first.

## Match results and your privacy

Finished games from the public lobby are listed on [decomp-lobby.com](https://decomp-lobby.com/games?game=mvc2), with
[stats](https://decomp-lobby.com/stats?game=mvc2) for the characters. You choose whether your name is on them. If you'd
rather not, you're "Anonymous", though the player you fought still sees your name. Games from a private lobby aren't
listed: only the two who played can see them.

We don't keep your email address, only a scrambled version of it. There's no chat, no ads and no tracking, and you can
delete your account whenever you like. The rest is in the [privacy page](https://decomp-lobby.com/privacy).

## Without the lobby

These need no sign-in. The other player can see your IP address, so play people you trust.

- **On your own network:** one of you picks **Host**, the other **Join on this network**.
- **Over the internet:** one of you picks **Host** and sends the code it shows. The other picks **Join with code or IP**
  and enters it. If a router gets in the way, the joining side shows a code too, and the host types that one in.

[PLAYING.md](port/dist/PLAYING.md#netplay) has the rest: the command line, `mvc2.cfg`, a relay of your own, settings for
a LAN tournament, and what each delay setting does.

## How it works

The rest of this page is for anyone reading or changing the code.

### An example

One player hosts, the other joins with the host's code:

```
mvc2 --host
mvc2 --join 600010-302N4H-MASW94
```

1. The host asks a STUN server what address and port the internet sees for its game socket. That, plus a random key
   that's new each time, makes its code.
2. The joining side reads the address from the code and sends a hello: its settings, a public key, and a tag made
   with the code's key.
3. The host checks the tag and answers with a welcome and a cookie. It keeps nothing until a ready comes back with
   the cookie, then sends go.
4. Both sides now share keys only they have. Each game restarts from the same defaults, and every packet from then
   on is encrypted.

On a LAN, `--join lan` finds the host by broadcast, with no code. A host can also go through a relay (`net_relay`),
so neither player sees the other's address.

### Where it lives

- `port/net/net_play.c`: the session, built on [GekkoNet](https://github.com/HeatXD/GekkoNet) (in
  `port/ext/gekkonet`; `VERSION.txt` lists our changes). The handshake, both modes, the LAN search, codes and checks.
- `port/net/net_udp.c`: the UDP socket and LAN broadcasts.
- `port/net/net_code.c`: room codes and STUN messages, with no I/O (`test_net_code.c` tests and fuzzes them).
- `port/net/net_relay.c`: a host's packets through a relay. `port/relay/mvc2_relay.c` is the relay itself, and
  `net_relay.h` describes its protocol.
- `port/net/lobby.c`: the online lobby's client, with its connection in `lobby_link.c` and its sign-in's QR code in
  `qr.c`. `lobby_turn.c` takes a match through a TURN service (`net_turn.c` is the client), and `lobby_relay.c` through
  the lobby's own relay. `port/sdl/lobby_view.c` draws its screens, on the PC and the MiSTer.
- `port/net/net_report.c`: a lobby match's finished games as whole numbers, read once a frame can't be rolled back any
  more, so both sides get the same. `lobby_report.c` sends them.
- `port/ext/monocypher`: [Monocypher](https://monocypher.org), for keys and encryption.
- `port/naomi/naomi_state.c`, `state_undo.c`, `port/sys/state_watch.c`: saving and loading the game's state for
  rollback, and the checksum both sides compare.
- The front ends: `port/sdl/netplay.c` (Windows, Linux), `port/mister/mister_net.c`, and `port/ctr/ctr_net.c` (the
  3DS, with its Netplay page in `ctr_netmenu.c`). Each fills in a `NET_FRONT`: its clock, the connecting screen,
  whether it can roll back, and its display's rate if that's fixed. The 3DS can play several sessions in one run:
  `net_close` ends one, and the game restarts after it.

### Rollback and delay-based

| | Rollback | Delay-based |
|---|---|---|
| How | predicts the other side's input and fixes frames when it arrives | each frame waits for the other side's input |
| Delay | each side's own, from the ping (`net_delay = auto`), picked again as each match starts | the longer of the two sides' |
| State | saved every frame, only what changed | never saved |
| Checksum | every 16th frame | part of the state hashed each frame, compared every 16th |

The two sides agree on the lower of their settings: if either can't roll back (a 3DS), both play delay-based. They
also need the same release (the game's code, `port/tools/game_id.py`) and the same game data.

In rollback each side plays with its own delay, and it only changes its own rollbacks. GekkoNet keeps the two sides
in step by how far ahead each one is, and counts each side's delay in that, so a side with 2 frames more delay runs 2
frames behind: the other side's input reaches it 2 frames sooner, and it rolls back that much less. With
`net_delay = auto` a side picks its delay from the ping 6 seconds in, as the game starts up, and again as each match
starts (a match is one fight: during its entrances, before its input counts). It reads GekkoNet's ping four times a
second and keeps the last 16 seconds, and picks enough frames for the trip of the middle ping, how far the pings
usually stray from it, and 4 ms to spare, up to `net_delay_most` (2, or 3 on a screen of 120 Hz or more). It raises
the delay at once, but lowers it only when two matches in a row want it lower. A delay raised repeats the side's last
input for the new frames, and one lowered leaves out as many new inputs, which is why it only changes then.

In delay-based play, auto picks the delay once, as the match starts, from the middle one of seven pings, so a slow
packet or two while joining don't raise it: enough for the trip, with about
half a frame to spare for a late packet. Off a wired LAN, packets often come late, and each one late pauses both
sides.

Delay doesn't change how many rollbacks there are: any frame shown on a guess is corrected when the guess was wrong.
It cuts how many frames a correction changes. The end report's "frames shown on a guess" line measures that (in
one test at a 130 ms ping, 4.1 frames with no delay and 0.7 with 3, while the other side's stayed near 3.3).

`net_delay = auto_delay` (prefer delay) is auto up to 6 frames, and `auto_rollback` (prefer rollback) auto up to 1.
If a match ends with auto at its most and big corrections, the end text suggests prefer delay.

Both sides play at the slower one's rate. A PC just takes that rate. A MiSTer's or 3DS's display runs at its own
fixed rate. In delay-based play, a side whose fixed rate is faster than the agreed one holds a few frames, spread
evenly: that refresh shows the last frame again and no game frame runs. That side plays one more frame of delay,
since its frames can line up with the other side's at any point. The 3DS never runs a frame it doesn't show: when
it's ahead, it waits for the other side's input, which holds the frame too. Its top screen runs at 59.83 Hz.
Against a PC, which takes that rate, it holds none. Against a MiSTer at the arcade's 59.01 Hz, it holds about one in
73.

Both sides have to run every frame exactly the same way. So denormals are flushed to zero (like the arcade's CPU),
there are no fused multiply-adds, and the checksum treats pointers the same on every machine. The game's timers count
each frame at the agreed rate, not a side's own measured one. The arcade's load queue behaves like the PC's on every
machine, and the Dreamcast's disc reads finish in the frame they're asked for.

### Safety

- Nothing from the network is loaded as state or handed to the game's code. A peer only sends checked handshake
  fields, inputs (masked to a player's buttons) and checksums. Saves are never sent.
- Over the internet, a hello must carry the code's key, and the host checks that first, so a scan learns nothing.
  A LAN or VPN join needs no key.
- The host keeps nothing for a hello, so fake hellos can't tie up the game.
- Each run makes new X25519 keys. Every packet after the start is sealed with XChaCha20-Poly1305. Forged, damaged or
  repeated packets are dropped.
- No answer to a stranger is bigger than the question, and answers are rate-limited.
- Custom colours are sent as plain colour values, never as the PNG. Each side checks what comes: the exact size and a
  real fighter. They only change what's drawn, not the game. `custom_colors = off` or `mine` hides the other player's.
- If the two games ever differ, the match ends and says so. Long gaps in the other side's input are counted and shown
  at the end. In rollback, so are the times the other side's new inputs come 3 frames or more apart, which a lag
  switch makes: the log has them all, and the end shows them from 10 on (a network makes a few a match).
- A session that doesn't start within a minute, or goes quiet for 10 seconds, ends.

### Finding each other

- **LAN:** the joining side broadcasts on the host's port (7000), and a host waiting for a player answers.
- **Code:** 18 characters holding the host's internet address, port and key. Most routers only let the joining side
  in once the host has sent something to it, so the joining side shows a code of its own, which the host can enter.
- **Address:** `IP:PORT`, on a LAN or VPN, or over the internet to a forwarded port with `net_open = on`.
- **Relay:** `mvc2-relay` on any server gives each host its own port, which goes in the host's code, and passes
  packets both ways. It keeps nothing for a request until the host has proved its address is real, needs a secret
  for anything the host asks for, and locks the port to the second player once they're in. Senders the host hasn't
  answered share one small rate limit and are the first to be dropped, so a flood can't swamp the host or push out
  the player it's talking to. It logs no addresses.

### Testing

Two copies on one machine:

```
mvc2 --host 7124
mvc2 --join 127.0.0.1:7124
```

- `MVC2_NET_LAG=ms,jitter,loss`: a bad connection.
- `MVC2_NET_CUT=every,for`: a lag switch, sending nothing for `for` ms every `every` ms.
- `MVC2_NET_MODE=delay`: delay-based play.
- `MVC2_GAME=1`: the host's `net_game = rematch`, which a test run leaves out too. Without netplay, it sets the game type
  of a game on this machine.
- `MVC2_SPEED=1`: the host's `net_speed = turbo`, which a test run (`MVC2_FRAMES`) leaves out.
- `MVC2_NET_DELAY_FIXED=1`: delay-based play uses the delay as set, not raised for the ping or a faster display.
- `MVC2_NET_DELAY_MOST=N`: like `net_delay_most`.
- `MVC2_NET_TEST_DELAYS=d,d,...`: rollback takes these delays as the matches start, one each, instead of auto's.
- `MVC2_NET_SUM_PARTS=N`: delay-based play's checksum hashes main RAM and the named data in N parts, one per frame
  (default 256; set the same on both sides).
- `MVC2_STATE_SUMS=file`, `MVC2_STATE_SUMS_AT=frame`: write the checksum's pieces from that frame on, for four frames
  (delay-based play hashes each whole; set the same on both sides), to find what differs after a desync.
  `build-pc/gen/arc/state_syms.txt` has the names.
- `MVC2_NET_FIXED=1` (PC): keeps in step the way a fixed-rate front end must. With `MVC2_FPS=59.01`, it acts like a
  MiSTer.
- `MVC2_NET_SOCK_THREAD=1` (Linux; `MVC2_NET_SOCK_CPU=N` picks the core): the socket's sends and reads run on their
  own thread. Sends go into a queue that the thread sends in order, and incoming packets go into a queue the session
  reads from. GekkoNet stays on the game's thread. It's on by default on a New 3DS, on core 2, because each socket
  call there waits on the system's socket service. `MVC2_NET_SOCK_THREAD=0` turns it off, `MVC2_NET_SOCK_CORE=N`
  picks the core, and `MVC2_NET_SOCK_WAIT=ms` sets how long it waits for a send (default 2). run.log's "the
  socket's calls a frame" line counts them.
- `MVC2_NET_STRESS=N`: roll back N frames every frame and run them again, comparing checksums.
- `MVC2_NET_TEST_DESYNC=frame`: this side alone holds left for 30 frames from there, to check the match ends.
- `MVC2_NET_RELAY=ip:port`: host through a relay.
- `MVC2_LOGIN_MS=ms`: how often a lobby match gets a new login for the TURN service (default ten minutes).
- `MVC2_NET_LOG=file`: each side's checksums, to compare.

On the 3DS (in `env.txt`, in Azahar or on the console; Azahar uses the PC's sockets, so `127.0.0.1` reaches a PC
build running next to it):

- `MVC2_NET=--host 7124` or `MVC2_NET=--join 127.0.0.1:7124`: start a session right away, like the command line.
- `MVC2_PRESS=300:netplay` and `2000:leave`: press the bottom screen's NETPLAY and LEAVE buttons at those frames.
- `MVC2_NET_MENU=down,down,a,wait,cancel,b`: steps through the Netplay page (up, down, left, right, a, b, cancel,
  wait), one for each screen it waits on. `MVC2_NET_TEXT=text` is what the keyboard types. `MVC2_NET_SHOTS=1` saves
  each screen as `netmenu_N.bmp`.
- `MVC2_SHOT_BOTTOM=1`: saves the bottom screen with each shot, as `bottom_N.bmp`.
- `MVC2_NET_O3DS=1`: lets an Old 3DS try anyway.

A test run (`MVC2_FRAMES`) keeps its own `MVC2_CLOCK`, not the session's, so set it the same on both sides. It
starts the arcade version when both are there; `MVC2_ROM=sdmc:/3ds/mvc2/no-arcade` makes it start the Dreamcast one.
With no frame limit, Azahar's clock runs fast, so a minute's wait for the other side lasts only a few seconds: start
the PC side first. For pacing tests, run it at real speed (`frame_limit=100`).
