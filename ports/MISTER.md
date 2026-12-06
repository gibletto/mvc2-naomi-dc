# Marvel vs. Capcom 2 on the MiSTer

The arcade game and the Dreamcast version, run on the DE10-Nano's ARM and drawn by the Pinedra GPU core. Pinedra
GPU must be installed first (release 20261123 or later for full speed; it runs from 20261115); it is not part of this
package, and no other core is needed.

- Pinedra GPU: [download and install it](https://www.patreon.com/pinedragpu/posts/pinedra-gpu-for-175129847) as its
  author describes on [Patreon](https://www.patreon.com/pinedragpu).

## Installing

Copy `mvc2-mister-VERSION.tar.gz` and `mvc2_setup.sh` into `/media/fat/Scripts`, then run `mvc2_setup` from the
MiSTer's Scripts menu. It says which Pinedra it found, puts the game's files in place, adds a `[MVC2 Pinedra]`
section to MiSTer.ini (after keeping a dated copy of it, `MiSTer.ini.mvc2-DATE`) and says which game data it
found. Run it again to update from a newer package; `mvc2_setup.sh --uninstall` removes it all except the game's
data and saves.

To update over the network instead, run `mvc2_update` from the Scripts menu: it downloads the latest release's
package from GitHub over HTTPS, checks its SHA-256 and installs it the same way (or says the latest is installed
already). Nothing is changed if the download fails.
The menu entries load Pinedra's core, `pinedra/config/Pinedra Collection.rbf`; with a Pinedra from before release
20261122, which called it Pinedra Config, they load that one, and after updating Pinedra, run `mvc2_setup` again.

Besides that section and the copy, it writes only these:

    /media/fat/MiSTer_MVC2                  the MiSTer main that starts the game on Pinedra's core
    /media/fat/_Other/MVC2 Arcade (Pinedra).mgl      the menu entries
    /media/fat/_Other/MVC2 Dreamcast (Pinedra).mgl
    /media/fat/Scripts/mvc2_setup.sh
    /media/fat/Scripts/mvc2_update.sh
    /media/fat/games/mvc2/                  the game (mvc2-pinedra, bin/), this README, licenses/, logs/

## The game's data

No game data comes with it:

- the arcade: MAME's `mvsc2.zip` in `games/mvc2/roms/mvsc2` (or its files, unzipped there). The first start
  unpacks the zip into `mvsc2.bin` beside it (136 MB, with a bar on the OSD);
- the Dreamcast: your own USA disc in `games/mvc2/disc`: a `.chd`, a `.gdi` with its tracks, a `.cue` with its
  `.bin`s, an `.iso` of track 3, or its files (`1ST_READ.BIN` and the rest). An image is read as it is, with
  nothing unpacked. Its files are read into memory (177 MB) as the game starts, as the arcade's are, so loads don't
  wait for the card: about 10 s of reading on the SD card or a USB drive, 40 s from a CHD, while the game goes on.

They can be on a USB drive or a network share instead, in `games/mvc2/roms/mvsc2` and `games/mvc2/disc` there, and
each is looked for on the USB drives, then the network shares, then the SD card, as MiSTer's cores look for their
games. A zip is unpacked beside it, or onto the SD card when its drive is read-only or full. The game itself and its
saves stay on the SD card. `MVC2_ROM=` and `MVC2_DC_DISC=` in `games/mvc2/env.txt` name another folder.

In the menu, under _Other, "MVC2 Arcade (Pinedra)" starts the arcade game and "MVC2 Dreamcast (Pinedra)" the
Dreamcast version. If what one needs is missing, it says so on the screen and goes back to the menu
(`games/mvc2/logs/last-run.log` has the details).

## Controls

Set the buttons once in the OSD (System, Define joystick buttons), as for any core. It asks for the game's own
buttons, in the game's order: LP, HP, A1 (light punch, heavy punch, assist 1), LK, HK, A2 (the kicks and assist 2),
Coin, Start, Test and Service, then 2nd A1 and 2nd A2, a second button for each assist on an eight-button stick or
pad (L2 and R2, say), and Pause. Test opens the arcade's test menu (difficulty, timer, free play).

A pad not set up yet plays as the cabinet, Y X L over B A R:

| Button      |                     |
|-------------|---------------------|
| D-pad       | move                |
| Y, X        | light, heavy punch  |
| B, A        | light, heavy kick   |
| L           | assist 1            |
| R           | assist 2            |
| Select      | coin                |
| Start       | start               |

Test, Service, the second assists and Pause are on no button until they are set. The first pad is player 1's, the
second player 2's.

The maps are kept in `config/inputs` as `MVC2 Buttons_input_*.map`. A map from an older version, by Pinedra's names
(A B X Y L R Select Start L2 R2 L3 R3, `MVC2 Pinedra_input_*.map`), is copied to the game's buttons at the next start
(L2 becomes 2nd A1, R2 2nd A2, L3 Test and R3 Service); the old map is left as it is.
In the test menu the D-pad moves, HK or Start chooses, and LK or Test goes back (the screen calls them A and B, their
buttons on a pad not set up). The Dreamcast version has its own options.

## The OSD

F12 (or the pad's OSD button) opens it. The analog video settings are Pinedra's own, set once for every game in
Pinedra Collection under Settings, Display (release 20261122 or later; the OSD says so): the analog output (31 kHz
480p or 15 kHz), interlaced or progressive at 15 kHz, 60 or 50 Hz (the game is made for 60), and which output the
frame rate follows. For a 15 kHz CRT, the line `PND_240P=1` in `games/mvc2/env.txt` draws the game in 240 lines,
shown without interlace; without it the game is 480 lines interlaced, as the board drew. The game's own settings (difficulty, timer and the rest) are in its options or the
arcade's test menu, and kept in `games/mvc2`.

The game's lines at the end of the OSD's page:

- **Pause** stops the game on the frame it shows, with PAUSED on it and the sound off, until **Resume** (the same
  line) or the Pause button. Either version; not in netplay or while a replay plays.
- **Game settings** has the arcade's test menu settings: difficulty, damage, timer speed, game speed, continue,
  join-in, event, sound, demo sound and free play, saved as the test menu saves them. The game reads all but free
  play only as it starts, so those say "(restart)": once one is changed, **Restart the game now** starts it again
  with them (or they take effect at the next start). Free play changes at once. Read only during netplay, and the
  Dreamcast version has its own Options instead.

The game runs at 59.94 frames a second, the TV's refresh set to match. As the arcade, in `games/mvc2/mvc2.cfg`:

```
rate = arcade
vsync = off
```

Started from Pinedra Collection (release 20261128 or later), the rate is the game's Frame rate in its settings
there: 59.79 Hz (Arcade 31kHz, its default), 59.01 Hz (Arcade 15kHz) or 59.94 Hz (the Dreamcast's). Pinedra
Collection writes it into `games/mvc2/mvc2.cfg` (and `PND_HZ` into `games/mvc2/env.txt`) at each start, over the
`rate` line there; the cfg's own `rate` counts only for the menu entries under _Other. Its entry starts the arcade
version. The other settings below stay the cfg's.

- **Speed.** `arcade` (59.79) is the board on a cabinet's VGA monitor at 31 kHz: Display's 31 kHz 480p. `arcade15`
  (59.01) is the board at 15 kHz, which draws 480 lines interlaced: Display's 15 kHz, interlaced, with the 240p mode
  off. Or give a rate from 57 to 61. The game asks Pinedra for its rate on the analog output (release 20261124 or
  later, GPU core 1.4.0; before it the game keeps the rate and the CRT stays near 60). `games/mvc2/logs/last-run.log`
  then says `pinedra: the analog output at 59.0050 a second for 59.0133 asked`. From Pinedra Collection, choose the
  same rate as its Frame rate: 59.79 Hz or 59.01 Hz.
- **Pacing.** With vsync on, the game waits for HDMI's refresh, which keeps MiSTer.ini's `video_mode` (60 Hz) even
  with no HDMI cable: the CRT scans at the rate but the game runs at 60. `vsync = off` paces the game by its own
  clock at the rate, as the CRT scans. Or keep vsync and have HDMI follow the rate: `vsync_adjust=1` or `2` under
  `[MVC2 Pinedra]` in MiSTer.ini. On a FreeSync TV on HDMI, `vrr = on` instead: each frame shown as it comes.

A TV with only S-Video or composite: `vga_mode=svideo` or `vga_mode=cvbs` in MiSTer.ini (with `vga_scaler=0`), and
15 kHz in Pinedra Collection's Display settings. Pinedra's core makes the colour (release 20261115 or later; not yet
tried on a real set).

MiSTer.ini's `spd_quirk` (1 to 3, for a board whose HDMI chip makes the OSD or the core lag) holds in the game too,
under `[MiSTer]` or `[MVC2 Pinedra]`; `games/mvc2/logs/wrapper.log` says `spd_quirk=N` when it's set. It's off
unless you set it: 3 is safe without Direct Video and a scaler made for the MiSTer.

`osc = HOST:PORT` in `games/mvc2/mvc2.cfg` sends the fight's state over the network as OSC, for a scoreboard or stage
lights on another machine (OSC.md, in the source, lists the messages); it is off by default. The sending is done on a
thread of its own, so the game's frame doesn't wait for it.

## Netplay

Two players over a LAN or the internet, against another MiSTer, a PC or a Steam Machine on the same release. F12,
then the game's page:

- **Host:** the game starts again and waits; the page shows your code to give the other player.
- **Join on this network:** joins the first game hosted on your network.
- **Join with a code:** the host's code, put together a character at a time.
- **Mode** and **Input delay:** delay-based with 1 frame (the default) is best on a wired LAN; rollback suits the
  internet.

The game comes back when the session ends. The settings are kept in `games/mvc2/netplay.txt`. Everything after the
handshake is encrypted, and only someone with your code can join from the internet. `PLAYING.md` on the project's
page has the rest.

## The ARM's clock

While the game runs, the Pinedra driver holds the DE10-Nano's ARM at 1000 MHz (release 20261121 or later) and
puts back the clock it found when the game ends. At 1000 MHz the arcade game's select and fights keep 60 frames a
second; at the MiSTer's own 800 MHz a few frames are lost, most of them while a pick loads. A board that doesn't
take 1000 MHz (the game hangs or the MiSTer stops answering): `PND_CPU_MHZ=800` in `games/mvc2/env.txt`.

## Quitting

Hold Start and Coin for two seconds: the game ends and the MiSTer's menu comes back. Or choose Core in the
OSD's System page and load another.

## Licences

The game's port is under the licence in `licenses/LICENSE.txt`. MiSTer_MVC2 is built from Main_MiSTer and is under
the GNU AGPL 3.0; its source is in `licenses/MiSTer_MVC2`. Pinedra GPU is © its author and is not included. Netplay uses
GekkoNet, zpp_bits and Monocypher, whose licences are beside it in `licenses`.

## How it fits together

- The menu entries `_Other/MVC2 Arcade (Pinedra).mgl` and `MVC2 Dreamcast (Pinedra).mgl` load Pinedra's core as
  "MVC2 Pinedra" (one setname: one MiSTer.ini section, one button map); MiSTer.ini's `[MVC2 Pinedra]` has the MVC2
  wrapper (`MiSTer_MVC2`) start the game there. Each names its version in a `<file>`
  path (`arcade`, `dc`), which the wrapper passes on as `--arcade` or `--dc`. When the game ends with 10 + a
  `PICK_` reason (its data missing or unreadable), the wrapper says so on the OSD, and while the first start
  unpacks the data it shows the progress the game puts on the shared page. It reads the core's video mode every
  500 ms as MiSTer's own main does, which sets the S-Video and composite colour up.
- The picture: each frame's lists drawn by rd_gl1 and swapped at the core's vblank. `MVC2_GL1` sets its options
  (default `less pool order clut`). `order`: the translucent list goes to the Pinedra driver in the game's own order
  as window-space vertices, and the driver orders and cuts it as the PVR did, on its thread on the second core;
  a frame with a corner far past the screen (the attract's sky) is ordered by rd_gl1. `clut`: a paletted texture goes
  as its indices and colours and the driver makes its texels, so the sprite pool isn't needed; the same pictures.
  Both need Pinedra release 20261123 (driver 0.5.44) or later, and `MVC2_GL1="less pool"` turns them off.
- The sound: made on the game's thread while the driver orders the list (the second core is its thread's), else on
  a thread of its own; resampled to 48 kHz and written to `/dev/MrAudio`, the ring the core
  plays; a read of the device gives the bytes it has left, and the sound is stretched by up to 0.5% to keep three
  frames there.
- The controls: the wrapper's pads from its shared page (`MVC2_JOY_SHM`), else `/dev/input/event*`: a keyboard as
  the PC's keys and pads by place, as on the PC; Start and Select held two seconds quits (Start and Coin on the
  wrapper's pads). SIGTERM ends the run.
- The log (`games/mvc2/logs/last-run.log`) has the start's lines and any error, written on a thread of its own:
  the card is mounted sync. `MVC2_STATS=n` adds each part's time a frame every n frames, the memory and rd_gl1's
  work, and a line for each frame over 50 ms (a run of `MVC2_FRAMES` has them every 300).

Test switches, as on the PC: `MVC2_FRAMES`, `MVC2_SHOT`, `MVC2_PRESS`, `MVC2_WAV`, `MVC2_SOUND=1`. And
`MVC2_MRAUDIO=0` (the sound made but not played), `MVC2_SNDTHREAD=0` (made on the game's thread), `MVC2_VSYNC=0`
(paced by the clock), `MVC2_FRAMELOG=file` (each frame's parts), `MVC2_PROF=file` (the CPUs sampled,
as address counts for `nm`).

## Building it

`tools/mister/build.sh VERSION OUTDIR` builds the package as the releases are made: the game in `tools/mister/Dockerfile`'s
toolchain (Debian bullseye's armhf gcc, for the MiSTer's glibc 2.31), MiSTer_MVC2 with `build-hps.sh`, then `package.sh`.
