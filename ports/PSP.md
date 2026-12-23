# Marvel vs. Capcom 2 on the PSP

The Dreamcast version, drawn by the PSP's GE. The arcade version needs 32 MB of game RAM, more than the PSP can
spare, so it's Dreamcast only.

It runs on a PSP-2000, PSP-3000 or PSP Go (all 64 MB) with custom firmware (tested with ARK-4). The PSP-1000 only
has 32 MB, which is too little: the game says so and stops. In PPSSPP, set Settings, System, PSP model to
PSP-2000/3000.

## The game's data

    ms0:/PSP/GAME/MVC2/
        EBOOT.PBP
        disc/           the USA Dreamcast disc: an image of it, or its files (1ST_READ.BIN and the rest)
        mvc2.cfg        settings
        mvc2.log        the last run's log
        env.txt         test switches, one NAME=value per line (see Testing)

`log = off` in `mvc2.cfg` (or `MVC2_LOG=off` in `env.txt`) writes no log and leaves the old one as it is. Turn it back
on before you report a bug.

Put the disc in `disc/`: a CHD, a GDI with its tracks, a CUE with its BINs, an ISO (or BIN) of track 3, or the
files already extracted. The first start unpacks an image into the folder, once. A CHD made with zstd
(`chdman createcd -c cdzs,cdfl`) unpacks fastest.

## Controls

| Button               |                                   |
|----------------------|-----------------------------------|
| D-pad, analog stick  | move                              |
| Square Triangle      | light, heavy punch                |
| Cross Circle         | light, heavy kick                 |
| L                    | assist 1                          |
| R                    | assist 2                          |
| START                | start                             |
| SELECT               | coin                              |
| SELECT + TRIANGLE    | options (pauses the game)         |
| SELECT + CROSS       | quit                              |

## Settings

SELECT + TRIANGLE opens the options over the game: CPU clock, screen (4:3 with pillars, 4:3, or stretched) and
volume. START goes back to the game. They're saved in `mvc2.cfg`, one `key = value` per line:

- `clock = 222`, `266` or `333`: the CPU speed in MHz (the bus runs at half). 222, the PSP's normal speed, is the
  default and lasts longest on battery. 333 plays smoothest and uses the most power. Other values round to the
  nearest of the three. A new clock takes effect the next time the game starts. The log shows the speeds you
  actually got.
- `scale = stretch` fills the screen (the default keeps 4:3).
- `volume = 0` to `100`: the game's volume (100, the default, is the arcade's own level).
- `pillars = off` leaves the bars beside the 4:3 picture black instead of showing the MARVEL and CAPCOM pillars.
- `renderer = soft` draws in software instead of with the GE, at 320 by 240 (`render = exact`: 640 by 480).

The power switch puts the PSP to sleep as usual. `MVC2_ME_SLEEP=0` in env.txt blocks the switch while the game
runs instead.

## Differences from the PC

- **Sprites.** A few hundred pixels per frame can differ from the PC's, where a scaled sprite lands exactly on the
  edge of a texel. `MVC2_GE_ATLAS=0` draws each small tile from its own texture instead of one shared texture.
- **3D scenes.** Big textures that are shrunk to under half size are drawn from half-size copies, which looks as
  sharp as the PC's picture scaled down. When a frame is short on time (most fights at 222 MHz), the half-size copies
  are used wherever a texture is shrunk at all. The HUD and menus stay sharp. `MVC2_GE_MIP_AUTO=0` in env.txt keeps
  the scenes sharp.
- **Sound.** The sound driver runs as C instead of on an emulated ARM7, and channels are mixed 64 samples at a time,
  so sounds come a touch sooner than on the PC. `MVC2_SNDNATIVE=1` and `MVC2_SNDCHUNK=16` in env.txt give the PC's
  exact sound, at about three times the cost. Sound plays about three frames behind. When the game stalls for long
  (a load), the sound fades out and back in.

## Testing

In `env.txt`:

- `MVC2_FRAMES=n`, `MVC2_SHOT=n,m`: stop after n frames, save those frames.
- `MVC2_DRAW_EVERY=n` draws only one frame in n (0: none; `MVC2_SHOT`'s frames always). `MVC2_RENDERER=soft`
  draws in software.
- `MVC2_WAV=name` saves the sound; `MVC2_SOUND=1` turns sound on in a test run.
- `MVC2_SNDLOG=1` logs sound timing and the queue every 300 frames while playing (test runs always do).
- `MVC2_ME=1` (the default) makes the GE's lists and the sound on the Media Engine. `MVC2_SNDME=0` makes the sound on
  a thread below the game's instead.
- `MVC2_SNDPACE=0` stops making the sound longer to catch up when frames fall behind.
- `MVC2_ADX_AHEAD=0` reads the music's next piece when it's needed, instead of ahead.

## Building it

With pspdev (the decomp is the folder above, or pass `-DMVC2_DECOMP=path`):

    psp-cmake -G Ninja -B build-psp
    ninja -C build-psp

That makes `build-psp/EBOOT.PBP`. The game's RAM is moved to where the PSP has memory (0x0A000000, the Dreamcast's
16 MB).
