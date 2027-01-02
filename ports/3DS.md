# Marvel vs. Capcom 2 on the 3DS

The arcade game and the Dreamcast version, on every 3DS and 2DS, the original models too. Both run at full speed,
60 fps. A New 3DS also gets its faster CPU turned on. A few screen changes (the title, the select screen, the load
before a fight) still pause for a moment while they read the SD card.

No game data comes with it. You need the MAME `mvsc2` set, the Dreamcast USA disc, or both.

## Installing

Copy the zip's `sd` folder to the root of the SD card. Then either install `mvc2.cia` with FBI, or start `mvc2.3dsx`
from the Homebrew Launcher. On an Old 3DS or 2DS, use the CIA: the 3dsx only has enough memory for the Dreamcast
version there.

Or install the latest CIA straight from FBI: Remote Install, Scan QR Code, and scan this. Then make the folders below
for the game's data.

![FBI QR code for the latest mvc2.cia](port/ctr/cia/install-qr.png)

    https://github.com/gibletto/mvc2-naomi-dc/releases/latest/download/mvc2.cia

Sound needs the usual `sdmc:/3ds/dspfirm.cdc`.

## The game's data

    sdmc:/3ds/mvc2/
        mvc2.3dsx
        roms/mvsc2/     MAME's mvsc2.zip, or its files
        disc/           the USA Dreamcast disc: an image of it, or its files
        mvc2.cfg        settings
        mvc2.log        the last run's log (mvc2_o3ds.log for the Old 3DS test build)

`log = off` in `mvc2.cfg` (or `MVC2_LOG=off` in an `env.txt` beside it) writes no log and no gpuhang files, and
leaves the old log as it is. Turn it back on before you report a bug.

The first start unpacks the ROM set into one file, `roms/mvsc2/mvsc2.bin` (136 MB). You can delete the zip or the
set's other files after.

For the Dreamcast, put any one of these in `disc/`:

| What                                   | Example                                                 |
|----------------------------------------|---------------------------------------------------------|
| a CHD                                  | `Marvel vs. Capcom 2 (USA).chd`                         |
| a GDI with its tracks                  | `disc.gdi`, `track01.bin`, `track02.raw`, `track03.bin` |
| a CUE with its BINs (Redump's set)     | `Marvel vs. Capcom 2 (USA).cue` and its three `.bin`s   |
| track 3 alone, raw or as an ISO        | `Marvel vs. Capcom 2 (USA) (Track 3).bin`, `mvc2.iso`   |
| the files already extracted            | `1ST_READ.BIN` and the rest                             |

The first start unpacks an image's files into `disc/` (210 MB, with a progress bar on the bottom screen). It only
happens once, and you can delete the image after. Leave room on the SD card for both the image and the files while
it unpacks. Don't turn the 3DS off while it runs; if you do, the next start just unpacks it again.

If both versions are there, it asks which to play (touch NAOMI or Dreamcast, or pick with left, right and A) and
saves your answer in `mvc2.cfg` as `mode =`.

## Controls

| Button            |                                   |
|-------------------|-----------------------------------|
| D-pad, Circle Pad | move                              |
| Y X               | light, heavy punch                |
| B A               | light, heavy kick                 |
| L (or ZL)         | assist 1                          |
| R (or ZR)         | assist 2                          |
| START             | start                             |
| SELECT            | coin                              |
| SELECT + START    | switch to the other version       |
| SELECT + B        | quit                              |

On the Dreamcast, Y X L B A R are its X Y L A B R.

The bottom screen's DIP button (arcade only) opens the arcade's test menu: game data and settings (difficulty,
damage, timer, continue, game speed and so on), plus free play. The D-pad picks, A sets and B goes back. SAVE & EXIT
keeps them, and the game restarts with them.

The REGION button (arcade only) picks the arcade board's country: Japan, USA, Export, Korea or Australia (see
PLAYING.md). Touch one or pick it with A; a new one restarts the game. B goes back.

## Settings

`mvc2.cfg` has one `key = value` per line:

- `scale = stretch` fills the top screen. The default is 1:1, 320 by 240, between Marvel and Capcom pillars.
- `wide = on` uses all 800 columns of the top screen: the game's 640 columns one to one, with only the rows halved.
  It's on by default on a New 3DS or New 2DS XL; `wide = off` goes back to 400. The original 2DS has no wide mode.
  The bottom screen's HI RES / LO RES button switches it.
- `pillars = off` leaves the sides black. The bottom screen's scale button goes round NATIVE (1:1 between the pillars),
  B. BARS (1:1 with the sides black, `pillars = off`) and STRETCH, and saves the choice in `mvc2.cfg`.
- `render = exact` draws at 640 by 480 and halves it: sharper, but slower.
- `volume = 0` to `100`: the game's volume, under the console's own slider (100, the default, is the arcade's
  own level).
- `freeplay = on` plays the arcade without coins (the DIP menu sets this too).
- `region = usa`, `japan`, `export`, `korea` or `australia`: the arcade board's country (the REGION button sets it).
- `arcade =` and `dc =` set other data folders.

## Netplay

Two players over a LAN or the internet, against another 3DS, a PC, Linux or a MiSTer. Both need the same release and
the same game data, and play the host's version (arcade or Dreamcast).

The online lobby isn't on the 3DS: play with a code, or on your own network.

It needs a New 3DS or New 2DS XL. An Old 3DS or 2DS falls too far behind, so there the page says so instead of
starting.

The 3DS only plays delay-based: each frame waits for the other side's input, and nothing is replayed (rollback costs
more than a frame here). If the other side is set to rollback, both sides play delay-based.

It's for friendly games, not tournaments. The 3DS's Wi-Fi adds latency and jitter that a wired PC or MiSTer doesn't
have, so the delay is often a frame or two longer. The 3DS screen runs at a fixed 59.83 Hz. Against a slower side (a
MiSTer at the arcade's 59.01 Hz) it shows about one frame in 73 twice, evenly, with one extra frame of delay to cover
them. Against a PC, which matches the 3DS's rate, it repeats none. It never skips a frame.

The bottom screen's NETPLAY button opens the Netplay page and pauses the game:

- **Host on port 7000** hosts on that UDP port (`net_port`).
- **Join on this network** joins the first host on your network.
- **Join by code or IP** asks for the host's code (like `600010-302N4H-MASW94`) or `IP:PORT` on the keyboard. The
  last one you joined is saved in `mvc2.cfg` as `net_last =` and offered again.
- **Delay** sets the frames of input delay (left and right). auto (the default) sets it from the ping; 0 to 10 sets it
  yourself. The longer of the two sides' delays is used. It's saved as `net_delay =`.
- **Turbo 1** or **Free speed** is the speed of the matches you host: always Turbo 1, or picked in the game as usual. It's
  saved as `net_speed =`.
- **Normal game** or **Rematch** is their game type. Rematch asks you both on the win screen if you want to fight again with
  the same teams. It's saved as `net_game =`.
- **Back** (or B) goes back to the game.

Touch a row, or pick it with up, down and A. A session restarts the game for the match.

While connecting, the bottom screen says what's going on. A host shows this 3DS's address and port, and once a STUN
server answers, its code to send the other player. A joiner shows its own code (in case the host asks for it) and
the ping. It also tells you when a game or player on your network is on another version. CANCEL (or B) gives up and
goes back to the page, with the game restarted on its own.

During the match the bottom screen shows the player, ping and delay. The version, controls, DIP, unlock and region
buttons are hidden, and SELECT+START does nothing. LEAVE leaves the match and keeps playing alone; SELECT+B quits. If the
other side leaves, the connection drops or the two games go out of step, the match stops, the game restarts on its
own, and the Netplay page says why, so you can try again or go back.

A session can also start with the game, set in `mvc2.cfg`:

- `net_host = 7000` hosts on that UDP port.
- `net_join = lan` joins the first host on your network. `net_join =` a host's code or `IP:PORT` joins that host.
- `net_delay`, as above.
- `net_port`, `net_stun`, `net_relay`, `net_open` and `net_peer` work like on the PC (see Netplay in PLAYING.md).

## Building it

See the 3DS section of `ports/README.md` in the source. The Old 3DS test build runs on a New 3DS the way an Old 3DS
would.
