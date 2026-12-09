# OSC output: the fight's state

The PC, Linux and MiSTer builds can send the fight's state over UDP as [OSC](https://opensoundcontrol.stanford.edu/)
messages, for scoreboards, stage lights, LED displays and visuals (TouchDesigner, Chataigne, Max). It only reads the
game and never changes anything in it. It's off until you tell it where to send. danielhuebert wrote the OSC output
for the Capcom vs. SNK 2 port; this is the Marvel vs. Capcom 2 version, with this game's messages.

## Turning it on

In `mvc2.cfg` (on the MiSTer, `games/mvc2/mvc2.cfg`):

```
osc = scoreboard-pc:9000      # HOST or HOST:PORT (9000 if none); off by default
```

`MVC2_OSC=HOST:PORT` does the same from the environment (so do `MVC2_OSC_HOST` and `MVC2_OSC_PORT`). The log says
`osc: sending to ...` when it starts.

The PC, Linux and MiSTer builds have it (`-DMVC2_OSC=OFF` leaves it out). The 3DS and PSP don't.

## The messages

It sends one OSC bundle per frame when something changed, and once a second otherwise, so a receiver started late
catches up. A bundle is under 1.4 KB, so it fits in one Ethernet frame.

A team's messages carry three values, one per character in the order they were picked. Each character keeps its
slot for the whole fight; `place` and `point` say who's fighting.

| Address                | Type | Meaning                                                               |
|------------------------|------|-----------------------------------------------------------------------|
| `/mvc2/frame`          | i    | the frame it was sent on                                              |
| `/mvc2/mode`           | s    | `arcade` or `dc`                                                      |
| `/mvc2/scene`          | s    | where the game is (below)                                             |
| `/mvc2/active`         | i    | 1 while a fight is on: a real one, or the attract mode's demo         |
| `/mvc2/p1/char`        | iii  | the characters, 0 to 58                                               |
| `/mvc2/p1/name`        | sss  | their names (`Ryu`)                                                   |
| `/mvc2/p1/health`      | fff  | vital / 144, 0 to 1; 0 once beaten                                    |
| `/mvc2/p1/red`         | fff  | where the red vital ends, 0 to 1: `red` - `health` can come back      |
| `/mvc2/p1/assist`      | iii  | assist types: 0 alpha, 1 beta, 2 gamma                                |
| `/mvc2/p1/place`       | iii  | each one's place in the team: 0 on point, 1 and 2 the partners, in the order the game draws their vitals |
| `/mvc2/p1/in`          | iii  | 1 while on screen: on point, called in to assist, or in a team hyper combo |
| `/mvc2/p1/point`       | i    | which of the three is on point, 0 to 2                                |
| `/mvc2/p1/gauge`       | f    | hyper combo gauge, 0 to 5: the level plus how far into the next one   |
| `/mvc2/p1/gauge/level` | i    | gauge level, 0 to 5                                                   |
| `/mvc2/p1/combo`       | i    | the team's combo hits, as the game counts them; back to 0 once the opponent recovers (the game's "N HITS" stays up a bit longer) |
| `/mvc2/p1/hyper`       | i    | while a hyper combo runs: 1, or 2 or 3 for the second or third in a delayed hyper combo chain; else 0 |
| `/mvc2/p1/hyper/team`  | i    | 1 during a team hyper combo                                           |
| `/mvc2/p1/cpu`         | i    | 1 while the CPU plays this side                                       |
| `/mvc2/p1/wins`        | i    | this side's win streak against the other player                       |
| `/mvc2/p2/...`         |      | the same for player 2                                                 |
| `/mvc2/time`           | i    | the clock, 99 to 0; -1 in a fight with no time limit                  |
| `/mvc2/stage`          | i    | the stage, from 0                                                     |
| `/mvc2/fight/no`       | i    | 0, or 1 and 2 against Abyss's second and third forms                  |
| `/mvc2/fight/state`    | i    | 0 and 1 before the entrances, 2 entrances, 3 ready, 4 fight, 5 over, 6 winner's pose, 7 Abyss's next form, 8 bonus, 9 leaving |
| `/mvc2/fight/winner`   | i    | once the fight is over (state 5 on), the side that won, 0 or 1; otherwise -1, also for a draw |
| `/mvc2/fight/result`   | i    | -1 while it's going, then 0 KO, 1 both teams beaten, 2 draw on time, 3 win on time |

The teams, the clock and the fight are only sent while `/mvc2/active` is 1.

`/mvc2/scene` is `boot`, `attract`, `demo` (the attract mode's fight), `select`, `versus` (the teams shown before a
fight), `fight`, `result` (after it), `continue`, `ending`, `gameover`, or `menu` (the arcade's test menu, or the
Dreamcast's mode menu).

## How it reads the game

Each game program (arcade and Dreamcast) is built with `port/game/fight.c`, which copies the fields above out of its
own `pl_work`, `vs_sys_work` and `SystemWork`, using that program's headers. `port/sdl/osc.c` calls the running
program's copy once per frame, after the game's frame, so it follows an F9 switch. On Linux and the MiSTer it sends
from its own thread, so the game never waits on the network. If the network can't take a bundle, it's dropped. In
netplay it reads the frame on screen, which a late input from the other side can still change.

## Without the game

`tools/osc-sim.py` sends the same bundles from a made-up match, so you can set up a receiver anywhere Python 3 runs:

```sh
python3 tools/osc-sim.py                                   # to 127.0.0.1:9000
python3 tools/osc-sim.py --p1 Ryu,Cable,Sentinel --p2 Storm,Magneto,Psylocke
python3 tools/osc-sim.py --host scoreboard-pc --port 9000
```

`--mode`, `--fps` and `--seed` (replay the same match) set the rest.
