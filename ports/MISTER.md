# Marvel vs. Capcom 2 on the MiSTer

The arcade game and the Dreamcast version, running on the DE10-Nano's ARM and drawn by the Pinedra GPU core.

You need Pinedra GPU installed first. Keep it up to date: release 20261130 or later has everything on this page, and
old ones run the game slower. It's not part of this package, and you don't need any other core.

- Pinedra GPU: [download and install it](https://www.patreon.com/pinedragpu/posts/pinedra-gpu-for-175129847) the way
  its author describes on [Patreon](https://www.patreon.com/pinedragpu).

## Installing

1. Copy `mvc2-mister-VERSION.tar.gz` and `mvc2_setup.sh` into `/media/fat/Scripts`.
2. Run `mvc2_setup` from the MiSTer's Scripts menu.

It tells you which Pinedra it found, puts the game's files in place, adds a `[MVC2 Pinedra]` section to MiSTer.ini
(after saving a dated copy, `MiSTer.ini.mvc2-DATE`), and tells you which game data it found.

- **Update from a newer package:** run `mvc2_setup` again.
- **Update over the network:** run `mvc2_update` from the Scripts menu. It downloads the latest release from GitHub
  over HTTPS, checks its SHA-256 and installs it (or says you're up to date). If the download fails, nothing changes.
- **Uninstall:** `mvc2_setup.sh --uninstall` removes everything except your game data and saves.

The menu entries load Pinedra's core, `pinedra/config/Pinedra Collection.rbf`. After updating Pinedra, run
`mvc2_setup` again.

Besides the MiSTer.ini section and its copy, setup only writes these:

    /media/fat/MiSTer_MVC2                  the MiSTer main that starts the game on Pinedra's core
    /media/fat/_Other/MVC2 Arcade (Pinedra).mgl      the menu entries
    /media/fat/_Other/MVC2 Dreamcast (Pinedra).mgl
    /media/fat/Scripts/mvc2_setup.sh
    /media/fat/Scripts/mvc2_update.sh
    /media/fat/games/mvc2/                  the game (mvc2-pinedra, bin/), this README, licenses/, logs/

## The game's data

No game data comes with it.

- **Arcade:** MAME's `mvsc2.zip` in `games/mvc2/roms/mvsc2` (or its files, unzipped there). The first start unpacks
  the zip into `mvsc2.bin` next to it (136 MB, with a progress bar on the OSD).
- **Dreamcast:** your own USA disc in `games/mvc2/disc`: a `.chd`, a `.gdi` with its tracks, a `.cue` with its
  `.bin`s, an `.iso` of track 3, or its files (`1ST_READ.BIN` and the rest). Images are read as they are, nothing
  gets unpacked. As the game starts, it reads the disc's files into memory (177 MB) in the background so loads
  don't wait on the card. That takes about 10 seconds from the SD card or a USB drive, or 40 from a CHD.

The data can also go on a USB drive or a network share, in `games/mvc2/roms/mvsc2` and `games/mvc2/disc` there. It
looks on USB drives first, then network shares, then the SD card, like MiSTer's cores do. A zip gets unpacked next
to itself, or onto the SD card if its drive is read-only or full. The game itself and your saves stay on the SD
card. To use another folder, set `MVC2_ROM=` or `MVC2_DC_DISC=` in `games/mvc2/env.txt`.

In the menu, under _Other, "MVC2 Arcade (Pinedra)" starts the arcade game and "MVC2 Dreamcast (Pinedra)" starts the
Dreamcast version. If something's missing, it says so on screen and goes back to the menu
(`games/mvc2/logs/last-run.log` has the details).

## Controls

Set up your buttons once in the OSD (System, Define joystick buttons), like for any core. It asks for the game's
buttons in this order:

- LP, HP, A1 (light punch, heavy punch, assist 1)
- LK, HK, A2 (light kick, heavy kick, assist 2)
- Coin, Start, Test, Service
- 2nd A1, 2nd A2: a second button for each assist, for an eight-button stick or pad (L2 and R2, say)
- Pause

Test opens the arcade's test menu (difficulty, timer, free play).

A pad that isn't set up yet plays like the cabinet, Y X L over B A R:

| Button      |                     |
|-------------|---------------------|
| D-pad       | move                |
| Y, X        | light, heavy punch  |
| B, A        | light, heavy kick   |
| L           | assist 1            |
| R           | assist 2            |
| Select      | coin                |
| Start       | start               |

Test, Service, the second assists and Pause have no button until you set them. The first pad is player 1, the
second is player 2.

Button maps are saved in `config/inputs` as `MVC2 Buttons_input_*.map`.

In the test menu, the D-pad moves, HK or Start picks, and LK or Test goes back. The screen calls them A and B,
which are those buttons on a pad that isn't set up. The Dreamcast version has its own options menu.

## The OSD

F12 (or the pad's OSD button) opens it.

**Video settings** are on its Video page, Pinedra's own. MiSTer keeps them for MVC2 separately from Pinedra
Collection's games. They cover:

- aspect ratio (Original, or Full screen to fill an HDMI screen);
- analog output (31 kHz 480p or 15 kHz), and interlaced or progressive at 15 kHz;
- 60 or 50 Hz (the game is made for 60), and which output the frame rate follows;
- for a CRT: picture position, visible area (one set in Pinedra Collection wins) and a flicker filter for 480i.

With a visible area under 100%, the game draws its whole picture straight into the smaller area. Nothing gets cut
off, and small text and the HUD's name plates are filtered so they stay readable. `MVC2_AREA=smooth` in
`games/mvc2/env.txt` draws 640x480 off screen and shrinks it with smoothing instead: softer all over, and it costs
the GPU a second pass. `MVC2_AREA=straight` does neither.

To make the game bigger on HDMI, set **Crop** on the OSD's Game settings page (or put `crop = 24` in
`games/mvc2/mvc2.cfg`). That cuts lines off the top and bottom (any number up to 120), and the rest fills more of
the screen. It applies from the next start. Leave it off on a CRT, where it stretches the picture taller instead.

For a 15 kHz CRT, add the line `PND_240P=1` to `games/mvc2/env.txt` to draw the game in 240 lines with no interlace.
Without it, the game is 480 lines interlaced, like the board drew it.

The game's own settings (difficulty, timer and so on) are in its options or the arcade's test menu, and saved in
`games/mvc2`.

The game adds these lines at the end of the OSD page:

- **Pause** freezes the game, with PAUSED on screen and the sound off, until you pick **Resume** (same line) or
  press the Pause button. Works in either version, but not in netplay or while a replay plays.
- **Game settings** has the arcade test menu's settings on two pages. Page 1: difficulty, damage, timer speed and game
  speed, then free play, continue, join-in, event and **Region** (the board's country, `region` in `mvc2.cfg`; see
  PLAYING.md). Page 2: sound, demo sound and **Volume** (0 to 100, `volume` in `mvc2.cfg`), **Palettes** (custom
  colours, see below), **Unlock all** (every character and stage at the select, `unlock = all`), **Crop** (see above),
  **Test menu** (opens the arcade's test menu) and **Default settings**. Go between the pages with the line above the
  footnote, or left and right on Back. They're saved the same way the test menu saves them. Free play and the volume
  change straight away, and so do the palettes. The ones marked `*` take effect when the game starts: change one and
  it shows "(new)", then pick **Restart to take the changes** (or wait for the next start). Settings you can't change
  right now (netplay, a replay, the test menu) are greyed out. The Dreamcast version has its own Options instead, so
  its page has just the volume, palettes, unlock all and crop. **Restart the game** starts just the game again, not
  the MiSTer.
- **Restart the game** is also the last line of the page, a quick way to start over. In netplay it leaves the
  session first, like the Netplay page's Leave.

## Your own songs

Put Ogg Vorbis files in `games/mvc2/music`, named after the song they replace: `SELC.ogg` is the character select.
The `README.txt` there has every name. `music = off` in `mvc2.cfg` turns them off, and `music_volume` (0 to 200) sets
how loud they are.

## Custom colours

You can give the fighters your own colours, from indexed PNGs:

1. Make a folder named `palettes` in `games/mvc2`.
2. Put your PNGs in it, named after the fighter and the button you pick them with: `ryu-hp.png`, or `ryu.png` for
   every button. PLAYING.md has the rest.

In netplay, you and the other player see each other's colours. You don't need any files to see theirs. **Palettes** on
the OSD's Game settings chooses between everyone's, only yours, or none.

## Speed and video sync

The game runs at 59.94 fps, with the TV's refresh set to match. To play at the arcade's speed, put this in
`games/mvc2/mvc2.cfg`:

```
rate = arcade
vsync = off
```

- **Speed.** `arcade` (59.79 fps) is the board on a cabinet's 31 kHz VGA monitor: use Display's 31 kHz 480p.
  `arcade15` (59.01 fps) is the board at 15 kHz, drawing 480 lines interlaced: use Display's 15 kHz, interlaced, with
  240p off. You can also give any rate from 57 to 61. The game asks Pinedra to run the analog output at that rate.
  `games/mvc2/logs/last-run.log` then shows a line like `pinedra: the analog output at 59.0050 a second for 59.0133 asked`.
- **Pacing.** With vsync on, the game waits for HDMI's refresh. That follows MiSTer.ini's `video_mode` (60 Hz), even
  with no HDMI cable plugged in, so the CRT scans at your rate but the game runs at 60. `vsync = off` makes the game
  keep its own time at your rate, matching the CRT. Or keep vsync and have HDMI follow the rate: set
  `vsync_adjust=1` or `2` under `[MVC2 Pinedra]` in MiSTer.ini. On a FreeSync TV over HDMI, use `vrr = on` instead,
  to show each frame as it comes.

**From Pinedra Collection**, the rate comes from the game's Frame rate setting there: 59.79 Hz (Arcade 31kHz, the
default), 59.01 Hz (Arcade 15kHz) or 59.94 Hz (Dreamcast). Pinedra Collection writes it into `games/mvc2/mvc2.cfg`
(and `PND_HZ` into `games/mvc2/env.txt`) on every start, over the `rate` line. So the cfg's own `rate` only counts for
the menu entries under _Other. Pinedra Collection's entry starts the version picked there, and the cfg's other
settings still apply. Pick Arcade 31kHz if Display is set to 31 kHz, or Arcade 15kHz for a 15 kHz CRT.

**S-Video or composite only:** set `vga_mode=svideo` or `vga_mode=cvbs` in MiSTer.ini (with `vga_scaler=0`), and 15
kHz in Pinedra Collection's Display settings. Pinedra's core makes the colour signal. We haven't tried this on a real
TV.

**spd_quirk:** MiSTer.ini's `spd_quirk` (1 to 3, for boards whose HDMI chip makes the OSD or core lag) works in the
game too, under `[MiSTer]` or `[MVC2 Pinedra]`. `games/mvc2/logs/wrapper.log` shows `spd_quirk=N` when it's set. It's
off unless you set it. 3 is safe without Direct Video and with a scaler made for the MiSTer.

## OSC output

`osc = HOST:PORT` in `games/mvc2/mvc2.cfg` sends the fight's state over the network as OSC, for a scoreboard or stage
lights on another machine. It's off by default, and it runs on its own thread, so the game never waits for it.
OSC.md in the source lists the messages.

## Netplay

Two players over a LAN or the internet, against another MiSTer, a PC or a Steam Machine on the same release.
[This guide](https://github.com/gibletto/mvc2-naomi-dc/blob/main/ports/NETPLAY.md) shows the lobby, with
pictures. Press F12 and go to the game's page:

- **Play online:** opens the lobby on the game's own screen, where you find someone to play. The first time, scan the QR
  code with your phone and sign in. Move with the stick; button 1 (LP) or Start chooses and button 2 (HP) goes back. You can host a game and
  keep playing while you wait. **Connection** is on Relay, which keeps your IP address from the other player. When playing
  directly would be much faster, you can pick **Join direct** for that match, if you both agree. If the relay is ever off, it asks you both before playing directly. Finished games are listed on the lobby's website, with
  your name only if you chose that when you signed up. To leave a match, hold Start and Coin, or use this page.
- **On screen:** what a match from the lobby shows at the top: nothing, names, names and ping, or all.
- **Host:** the game restarts and waits. The page shows your code to give the other player.
- **Join on this network:** joins the first game hosted on your network.
- **Join with a code:** enter the host's code, one character at a time.
- **Mode** and **Input delay:** leave them on Rollback and Auto, which suit a LAN and the internet alike. Auto (prefer
  delay) gives a long-distance match fewer corrections for a little more delay, and Auto (prefer rollback) does the
  opposite. Your delay only changes your own screen: if the other player seems to teleport, pick Auto (prefer
  delay). More delay, less teleporting. Delay mode is for a wired LAN tournament. The page explains
  each choice.

The game comes back when the session ends. The settings are saved in `games/mvc2/netplay.txt`. Everything after the
handshake is encrypted, and only someone with your code can join you from the internet. `PLAYING.md` on the
project's page has the rest.

## CPU speed

While the game runs, the Pinedra driver sets the DE10-Nano's ARM to 1000 MHz, and puts the old clock back when the
game ends. At 1000 MHz the arcade game holds 60 fps in the select screen and fights. At the MiSTer's usual 800 MHz it
drops a few frames, mostly while a pick loads. If your board can't handle 1000 MHz (the game hangs or the MiSTer stops
responding), add `PND_CPU_MHZ=800` to `games/mvc2/env.txt`.

## Lurches and dropped frames

The game needs nearly all of one of the ARM's two cores. Anything else that takes time on it makes the game drop
frames, from small hitches to big lurches. Known causes:

- Danik's Hybrid Ports
- an old version of Zaparoo or Pinedra; update them
- certain Bluetooth pads, keyboards and adapters. A wired pad, or the pad's own USB dongle, avoids it

If you still see lurches, please post `games/mvc2/logs/last-run.log` in a GitHub issue. It lists your devices and
the programs running, and for each lurch, what took the time.

## Quitting

Hold Start and Coin for two seconds: the game ends and the MiSTer menu comes back. Or pick Core on the OSD's System
page and load another one.

## Reporting a problem

Send these files with your report:

    /media/fat/games/mvc2/logs/last-run.log
    /media/fat/games/mvc2/logs/wrapper.log

They have what the game and Pinedra's driver said during the last run. Nothing needs turning on:

- **Slowdown:** a minute with any late frames gets a line saying how many and the worst one, and the end of the run
  adds a summary.
- **Freezes:** if the game stops for 5 seconds or more, the log says where it was stuck.
- **Crashes:** the log has the crash's stack.
- **Picture problems:** Pinedra's driver counts the ways a frame can go wrong (draws it couldn't fit, a full bin
  heap, calls it ignored, texture memory running short). The log gets a line when any of them changes, and the end
  of the run lists them all.

If you've started the game again since, the run before is in `previous-run.log` next to them. Pinedra Collection's
own bug report doesn't include these. Send that too if you have it.

To write no logs at all, put `log = off` in `games/mvc2/mvc2.cfg`, or `MVC2_LOG=off` in `env.txt`. The old logs are
left as they are. Saves and settings are still saved. Turn it back on before you report a problem.

## Licences

The port is under the licence in `licenses/LICENSE.txt`. MiSTer_MVC2 is built from Main_MiSTer and is under the GNU
AGPL 3.0; its source is in `licenses/MiSTer_MVC2`. Pinedra GPU is © its author and isn't included. Netplay uses
GekkoNet, zpp_bits and Monocypher, whose licences are in `licenses` too.

## How it works

- The two menu entries load Pinedra's core as "MVC2 Pinedra", so the game gets one MiSTer.ini section and one button
  map. That section has MiSTer_MVC2 (a build of MiSTer's main program) start the game instead of Pinedra's own
  menu, passing `--arcade` or `--dc`. MiSTer_MVC2 keeps the OSD and pads working, shows the unpack progress, and
  shows an error on the OSD if the game's data is missing.
- The picture is drawn with OpenGL through Pinedra's driver (`port/render/rd_gl1.c`). `MVC2_GL1` sets its options; the
  default is `less pool order clut mips ztile sfilter`. `order` and `clut` hand some work to the driver.
  `MVC2_GL1="less pool"` turns them off. `sfilter` and `smooth` are the two ways to draw a smaller visible area
  (above); `MVC2_AREA` picks one without retyping the rest.
- Sound is resampled to 48 kHz and written to `/dev/MrAudio`, which the core plays.
- Pads come from MiSTer_MVC2. Without it, the game reads `/dev/input/event*`: a keyboard works like the PC's keys,
  and pads go by button position, like on the PC. Holding Start and Select for two seconds quits.

## Testing

- `games/mvc2/logs/last-run.log` has the start-up lines and any error.
- `MVC2_STATS=n` logs each part's time per frame every n frames, plus memory and drawing stats, and a line for any
  frame over 50 ms.
- Same as on the PC: `MVC2_FRAMES`, `MVC2_SHOT`, `MVC2_PRESS`, `MVC2_WAV`, `MVC2_SOUND=1`.
- `MVC2_MRAUDIO=0`: sound made but not played.
- `MVC2_SNDTHREAD=0`: sound made on the game's thread.
- `MVC2_VSYNC=0`: paced by the clock instead of vsync.
- `MVC2_FRAMELOG=file`: each frame's parts.
- `MVC2_PROF=file`: CPU samples, as address counts for `nm`.

## Building it

`tools/mister/build.sh VERSION OUTDIR` builds the package the same way releases are made: the game with
`tools/mister/Dockerfile`'s toolchain (Debian bullseye's armhf gcc, matching the MiSTer's glibc 2.31), MiSTer_MVC2
with `build-hps.sh`, then `package.sh`.
