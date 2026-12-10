# Ports

Marvel vs. Capcom 2, both the NAOMI arcade game and the Dreamcast version, ported to PC, Linux, 3DS, PSP and
MiSTer. It's built from the decompilation in the rest of this repo. It's not an emulator: the game's own C is
compiled for each machine, and the port fills in what the arcade board, the Dreamcast and Sega's libraries did.

**No game data is included.** You need the MAME `mvsc2` set (the zip or its files), and for the Dreamcast version,
your own USA disc.

## Playing

- **Windows:** unzip a release, put the game's data in `roms/mvsc2` and `disc` next to `mvc2.exe`, and run it.
  `PLAYING.md` has the keys and settings.
- **Linux:** the same, with the `.AppImage`.
- **3DS:** see [3DS.md](3DS.md).
- **PSP** (Dreamcast version only): see [PSP.md](PSP.md).
- **MiSTer** (with the Pinedra GPU core): see [MISTER.md](MISTER.md).
- **Scoreboards and lights:** [OSC.md](OSC.md) sends the fight's state over the network (PC, Linux and MiSTer).

For the Dreamcast version, put any one of these in `disc` (PC, 3DS and PSP alike):

| What                                   | Example                                                 |
|----------------------------------------|---------------------------------------------------------|
| a CHD                                  | `Marvel vs. Capcom 2 (USA).chd`                         |
| a GDI with its tracks                  | `disc.gdi`, `track01.bin`, `track02.raw`, `track03.bin` |
| a CUE with its BINs (Redump's set)     | `Marvel vs. Capcom 2 (USA).cue` and its three `.bin`s   |
| track 3 alone, raw or as an ISO        | `Marvel vs. Capcom 2 (USA) (Track 3).bin`, `mvc2.iso`   |
| the files already extracted            | `1ST_READ.BIN` and the rest                             |

On the PC, a GDI, CUE or ISO is read as it is. A CHD gets unpacked into `disc` on the first start, because reading
one in place slows down every load (it's still read in place if `disc` isn't writable). The 3DS and PSP unpack any
image. A CHD made with zstd (`chdman createcd -c cdzs,cdfl`) unpacks fastest.

Sound: the game's own sound driver runs on an emulated ARM7 and DSP, and the port decodes the Dreamcast's ADX music.
`MVC2_SOUND=0` turns sound off and `MVC2_WAV=file` records it. The 3DS skips the DSP; `MVC2_REVERB=1` adds a cheap
reverb instead.

Library routines the port doesn't have yet are stubs that say so in the log (`port/tools/gen_host.py`).

## How it fits together

- `CMakeLists.txt` compiles the decomp's C as it is (`MVC2_DECOMP`), twice: once as the arcade program and once as
  the Dreamcast one (`TARGET_DC`, with `src/dc`). `port/include/port_prefix.h` stands in for SHC's built-ins. Each
  program becomes one object (`arc.o`, `dc.o`) with a single global name (`arc_program`, `dc_program`), so both link
  into one executable.
- `port/tools/gen_host.py` finds what a program uses that nothing defines: data loaded from your ROM or disc at
  start-up, fixed buffers, and stubs for library routines the port doesn't have yet.
- `port/naomi/` is the board: main RAM at its arcade address (0x0C000000), the cartridge ROM, interrupts, and the
  port's versions of Sega's library routines.
- `port/dc/` is the Dreamcast's extra parts: loading `1ST_READ.BIN`, the disc (gdFs) over a folder, Shinobi, the
  memory card and the ADX decoder.
- `port/snd/` is sound: the AICA's ARM7 and DSP running the game's sound driver, and Sega's sound libraries on top.
- `port/sdl/` is the PC front end (`start.c` picks the version from the data it finds), `port/ctr/` the 3DS one.
  `port/sys/` runs the game as a coroutine and makes division by zero give 0, like SHC's code did.

## PC (Windows, MSYS2 mingw32)

It's 32-bit, because the game stores addresses in 32 bits. You need `mingw-w64-i686-gcc`, `-cmake`, `-ninja`,
Python 3 and SDL3. For SDL3, use MSYS2's `mingw-w64-i686-sdl3` if it still has one, or the `i686-w64-mingw32` folder
from libsdl's `SDL3-devel-VERSION-mingw.tar.gz`, passed as `-DCMAKE_PREFIX_PATH=FOLDER`. From this folder:

    cmake -G Ninja -B build -DCMAKE_C_COMPILER=gcc
    ninja -C build
    build/mvc2 [--arcade | --dc] [FOLDER]

The game's C, symbols and pointer tables come from the folder above. To use a separate checkout of the decomp, pass
`-DMVC2_DECOMP=FOLDER` and make its tables with `tools/pointers.py` (and `PROGRAM=dc`).

`cmake --install build --prefix FOLDER` makes a folder to play from: both executables, SDL's DLL, `PLAYING.md` and a
sample `mvc2.cfg` from `port/dist` (an existing one is kept).

### Speed

Both versions run at 59.94 fps, the Dreamcast's rate, whatever your monitor's refresh rate. A timer paces the game;
vsync only lines each frame up with a refresh. `rate` in `mvc2.cfg` changes the speed and the sound together:

- `dc` (the default): 59.94 fps.
- `arcade`: 59.79 fps, the arcade board on a 31 kHz monitor.
- `arcade15`: 59.01 fps, the board at 15 kHz.
- or any number from 57 to 61.

If vsync would slow the game down (the display is slower than the rate), it gets turned off and the log says so.
`vsync = on` or `off` decides it yourself. For tests, `MVC2_FPS=n` sets any rate and `MVC2_FPS=0` runs flat out.

### Drawing

The GPU draws the game through SDL_GPU (Direct3D 12 or Vulkan), following the PowerVR2's rules, at your window's
resolution. In `mvc2.cfg`:

- `resolution = 1` to `12` draws at that multiple of 640 by 480 instead (`4.2`, say).
- `aa = 2` to `4` draws that many times bigger again and filters it down.
- `sprites` sets how sprites, the HUD and text look when drawn bigger: `sharp`, `smooth`, `pixel` and `arcade` take
  their colours from the 640 by 480 frame's pixels, like the arcade shows them. `texel` reads the art's own pixels
  instead, so they all come out the same size, and draws at the window's size. At `resolution = 4.2` (2688 by 2016)
  each pixel of the art is exactly 7 by 9; at 1920 by 1440 it's 5 by 6.43.
- With `texel` and `scale = integer`, the frame is shown pixel for pixel in the middle of the window: 2688 by 2016 if
  the screen is that big (a 4K screen has bars), else 1920 by 1440 or 1280 by 960.
- `texel_grid = shared` (the default) puts all sprites on one grid of the art's pixels, so a character's parts meet
  with no slivers or gaps. `object` gives each sprite its own grid. [SPRITES.md](SPRITES.md) shows it in pictures.
- `hud` sets how the timer, gauges, words and menus look: `arcade` (the default) uses the 640 by 480 frame's own
  pixels as blocks, `smooth` filters them like the game does, and `sharp` draws them like sprites.

If SDL_GPU can't start (no Vulkan or Direct3D 12), OpenGL draws the game instead, the same way the MiSTer does
(`port/render/rd_gl1.c`, `port/sdl/gl_sdl.c`). It draws at the same sizes, but without `aa`, `sprites` or `hud`.
`renderer = gl` picks it.

`renderer = soft`, or neither of the above starting, draws in software at 640 by 480 on all the CPU's threads
(`MVC2_RDTHREADS=n` sets the count; the picture is the same either way). `render =` in `mvc2.cfg` sets its quality,
and `MVC2_RDQUALITY` overrides that for one run:

- `exact` (the default): every pixel as the PowerVR2 draws it.
- `fast`: nearest texel, one mip level per triangle.
- `lite`: close to exact, in integers. `lite+fast` is the quickest at 640 by 480.
- `half`: draws at 320 by 240 and shows each pixel as four. About 3.5 times faster, but small text and sprites lose
  detail. Also `fast+half`.
- `nofog`: no fog.
- `nosort`: see-through triangles aren't sorted per pixel.

### Build options

- The front end uses SDL3 (`SDL3.dll` next to the executable). `-DMVC2_SDL3=OFF` builds with SDL2
  (`mingw-w64-i686-SDL2`) instead, software drawing only.
- If the GPU can't start, the game says why and falls back to OpenGL or software. Test runs draw in software unless
  `mvc2.cfg` names a renderer.
- `-DMVC2_FMAC=OFF` rounds the SH-4's fused multiply-adds twice (multiply, then add), like Flycast Dojo. It's for
  checking against Fightcade replays. The default rounds once, like the real board.
- `-DMVC2_RAM_BASE=0x0A000000` puts the game's 32 MB of RAM there instead of at 0x0C000000, for a machine that can't
  use that address. It must be a multiple of 64 KB and clear of 0x0C000000-0x0E000000.
- `-DMVC2_RAM_SIZE=0x01000000` maps only the Dreamcast's 16 MB, for a build that only runs the Dreamcast version.

### Test runs

`build/mvc2dc` is the Dreamcast version alone. Test runs show no message boxes and run flat out unless `MVC2_FPS` is
set.

- `MVC2_FRAMES=n` stops after n frames.
- `MVC2_SHOT=n,m,...` saves those frames as `shot_n.bmp` (on the GPU, the window's picture at 640 by 480).
- `MVC2_PRESS=n:key,...` has player 1 press `start`, `up`, `down`, `left`, `right` or `b1` to `b6` at frame n.
  `n:coin` adds a coin and `n:switch` switches versions.
- `MVC2_GPUSTATS=file` (GPU renderer) writes a header and then a line a frame drawn: its number (as `MVC2_SHOT`
  counts), CPU times of each part of `rd_gpu.c`'s frame, the lists' sizes, what the translucent sorter did, its steps
  and peels, the GPU calls recorded, then the parts of `tex_ms` (`texloop_ms`, the `texture()` loop, and `upload_ms`,
  what `upload_pending` sent and the copy pass's end) and of `build_ms` (`b_*_ms`), `vbuf_ms` (the copy pass's start,
  the vertices' upload and the fog, in no other column), the frame's states, and the textures, kilobytes and palette
  `upload_pending` sent (the header names the columns). Then the cuts: `cross` the pairs of translucent records each
  nearer somewhere (blocks included) before any cut, `cuts` the lines a record was cut along (one per line, at the
  crossing pairs and again in the groups that still tangle), `pieces` the records the cuts added, `peel_cost` the peel
  model's screens of fragments summed over the frame's peels, `cut_pairs` the crossing pairs cut and `tangle_pairs`
  the pairs of the cuts in the groups that still tangle (two a pair of records). The last four are `MVC2_GPUCUT=1`'s
  rule, before any cut: `rule_frags` the millions of fragments its model gives the tangled groups' peels, `rule_pairs`
  their crossing pairs, `rule_edges` their orders within, `rule_chosen` the groups it chose, counted at each of its two
  steps (one with no crossing pair passes the first at no cost). After a cut, `two_way` and `ties` count only the pairs
  looked at again.
- `MVC2_GPUSTATS_SYNC=1` (with `MVC2_GPUSTATS`) waits for each frame's GPU work after submitting it and puts that time
  in `gpu_ms`. The CPU and GPU no longer overlap, so the frame rate is not the usual one.
- `MVC2_GPUSTATS_DUMP=n,m,...` (with `MVC2_GPUSTATS`) writes `file.n.txt` for those frames: the translucent list's
  records as the sorter saw them (after the cuts: `piece_of` the record a piece was cut from, `corners` the corners
  of its part of the game's triangle, 0 for a whole record, -1 for a piece with none), its steps and its batches.
- `MVC2_GPUCUT` (GPU renderer) sets how the translucent sorter cuts the triangles whose planes cross along the line
  where they meet, so that each piece can be ordered and needs no depth peel. `1` (the default) cuts a group of
  records that tangle only where the cuts' sorting time, estimated from its crossing pairs (then, for what still
  tangles, from the pairs of the further cuts), is below its peel's GPU time, estimated from the peel's fragments at
  the frame's size; a frame's cuts are estimated at 4 ms at most, the groups that gain most first, and the rule reads
  no clock. `0` makes no cut (the sorter as before), `3` cuts every tangle whatever it costs, `2` cuts every crossing
  pair and then peels the whole list (for comparing the pieces' pixels with `MVC2_GPUSORT=0`, which peels all of the
  translucent list without sorting it). It cuts only with exact edges (`MVC2_GPUEDGES=0`, the GPU's own edges, makes
  none).
- It runs the arcade version unless you pass `--dc`.
- No memory card unless `MVC2_VMU=FILE` (a missing file is a blank card).
- `eeprom.bin` and `backup.bin` live in the current folder.
- Only `MVC2_UNLOCK`, `MVC2_FREEPLAY` and `MVC2_REGION` count, not `unlock =`, `freeplay =` or `region =`.
- `MVC2_CLOCK=seconds` (UTC) fixes the clocks.

### Controls

Keyboard:

|                | Player 1 | Player 2 |
|----------------|----------|----------|
| move           | arrows   | I J K L  |
| punch (L, H)   | A S      | R T      |
| assist 1       | D        | Y        |
| kick (L, H)    | Z X      | F G      |
| assist 2       | C        | H        |
| start          | 1        | 2        |
| coin           | 5        |          |

Controllers: the first one plugged in is player 1, the second is player 2. Buttons go by position, with the Xbox
letter in brackets:

| Button                 |                    |
|------------------------|--------------------|
| d-pad, left stick      | move               |
| West (X), North (Y)    | light, heavy punch |
| South (A), East (B)    | light, heavy kick  |
| left or right shoulder | assist 1           |
| left or right trigger  | assist 2           |
| Start                  | start              |
| Back                   | coin               |

So on an arcade stick the top row punches and the bottom row kicks, like the cabinet. On the Dreamcast, the six
buttons (light punch to assist 2) are its X Y L A B R. A `gamecontrollerdb.txt` next to the executable adds
controllers SDL doesn't know.

| Key                          |                                                                   |
|------------------------------|-------------------------------------------------------------------|
| F1, or Back + right shoulder | controls screen (pauses the game)                                 |
| F2                           | the arcade's test menu (arcade only)                              |
| 9                            | the arcade's service button                                       |
| F3                           | frame times and frame rate                                        |
| F9                           | switch to the other version                                       |
| F10                          | scaling: `aspect` (4:3), `integer` (whole multiples) or `stretch` |
| F11, Alt+Enter               | full screen, `desktop` or `exclusive` (set in F1's FULL SCREEN)   |
| Escape                       | quit                                                              |

On the controls screen, Enter sets a control from the next key or button you press, Delete puts back its default,
and Escape closes it. It also sets the renderer, the picture and full screen. `mvc2.cfg` keeps the controls, one per
line (`p1 b1 = key:A, pad:x`), plus the settings, the scaling and the window size.

F2 opens the arcade's test menu: game data and settings (difficulty, damage, timer, continue, game speed and so on),
plus free play. Arrows choose, Enter sets, Escape goes back. SAVE & EXIT writes `eeprom.bin` (and `freeplay = on`
or `off` in `mvc2.cfg`), and the game restarts with the new settings. On the 3DS, the bottom screen's DIP button
opens it.

`unlock = all` in `mvc2.cfg` (or `MVC2_UNLOCK=1`) lets you pick every character, colour and stage. Your saves still
only keep what you really unlocked.

Saves sit next to the executable: the Dreamcast memory card is `vmu_save_A1.bin` (a 128 KB VMU image, the same as
Flycast's), and the arcade's settings and bookkeeping are `eeprom.bin` and `backup.bin`.

## Linux (32-bit x86 and ARM)

On x86 it's the same 32-bit (`i686`) build as on Windows, for a Steam Machine or any x86-64 system with 32-bit
libraries. Releases are built with `sh tools/linux/build.sh VERSION OUTDIR`, inside `tools/linux/Dockerfile`'s image
(Debian bullseye, so it needs glibc 2.31 or newer, with SDL 3.4.2). That makes `mvc2-linux-VERSION.tar.gz`: the
Windows zip's files, with `MvC2-VERSION-i686.AppImage` in place of the executables. Run from the AppImage, the game
keeps its data, `mvc2.cfg` and saves in the AppImage's folder.

To build it yourself, with gcc's 32-bit libraries and an i686 SDL3:

    cmake -G Ninja -B build-linux -DCMAKE_C_FLAGS=-m32 -DCMAKE_PREFIX_PATH=SDL_PREFIX
    ninja -C build-linux

Drawn in software, its frames match Windows' bit for bit.

32-bit ARM (`armhf`: a Raspberry Pi's 32-bit OS, the MiSTer's Cortex-A9) builds natively or with a cross compiler,
against SDL3 or SDL2. Cross-building from Debian, with SDL built for `armhf`:

    cmake -G Ninja -B build-arm -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=armv7l \
          -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon" \
          -DCMAKE_FIND_ROOT_PATH=SDL_PREFIX
    ninja -C build-arm

Main RAM goes at 0x0C000000 like on Windows; if it can't, the game says so and stops. Stick to plain `armv7-a`, like
the distros do: with a `-mcpu` that has hardware division (Cortex-A7, A15, A53), a remainder by zero gives the
dividend instead of 0, which isn't what the arcade does.

## 3DS (devkitARM, libctru, citro3d)

One build covers the Old 3DS and 2DS, and turns on the faster CPU on a New 3DS. With `DEVKITPRO` set:

    cmake -G Ninja -B build-3ds -DCMAKE_TOOLCHAIN_FILE=port/cmake/3ds-native.cmake
    ninja -C build-3ds

That makes `mvc2.3dsx`, plus `mvc2.cia` if `makerom` and `bannertool` are on the path. On an Old 3DS the arcade
version needs the CIA: it asks for the 80 MB memory mode, which leaves room for a ROM cache. The 3dsx only gets
64 MB, so there it runs just the Dreamcast version.

`-DOLD_3DS_TEST=ON` makes the Old 3DS test build. It runs on a New 3DS like an Old 3DS would: its own title, no
faster CPU, and only an Old 3DS's memory (64 MB as a 3dsx, 80 MB as the CIA).

Everything lives in `sdmc:/3ds/mvc2`: `mvc2.cfg`, `roms/mvsc2` and `disc` like on the PC, and `mvc2.log`. The first
start unpacks the ROM set into one file, `roms/mvsc2/mvsc2.bin` (136 MB).

The GPU draws at 320 by 240, 1:1 in the middle of the top screen.

- `scale = stretch` (or `MVC2_STRETCH=1`) stretches it across.
- `render = exact` draws at 640 by 480 and halves it (slower).
- `wide = on` (or `MVC2_WIDE=1`, the default on a New 3DS) uses all 800 columns of the top screen: 640 by 240
  between the pillars, or 640 by 480 halved down the screen with `render = exact`.

Test runs read `env.txt`'s `NAME=value` lines as environment variables (`MVC2_FRAMES`, `MVC2_SHOT`, `MVC2_PRESS` work
like on the PC).

## PSP (pspdev)

Only the Dreamcast version for now: the arcade one needs 32 MB of game RAM, more than the PSP can spare. It needs a
PSP-2000, PSP-3000 or PSP Go (64 MB) with custom firmware. [PSP.md](PSP.md) has the rest.

## Which game it runs

At start-up `mvc2` looks for each version's data. It checks the files are there and the right size, but doesn't
read them through.

- **Arcade:** the MAME `mvsc2` set (`epr-23085a.ic11` and `mpr-23048.ic17s` to `mpr-23084.ic32s`), or its
  `mvsc2.zip` in the folder or next to it. The first start unpacks the zip into `mvsc2.bin`.
- **Dreamcast:** the USA disc's files (`1ST_READ.BIN` and the rest), or an image of the disc: a `.chd`, a `.gdi`
  with its tracks, a `.cue` with its `.bin`s, an `.iso` of track 3, or track 3's `.bin` alone.
  - The PC reads images in place, except a CHD, which it unpacks once (`MVC2_DISC_CHD=1` reads a CHD in place).
  - The handhelds unpack any image once (`MVC2_DISC_IN_PLACE=1` reads it in place, `MVC2_DISC_CHD=1` a CHD too).
  - Unpacking writes each file as `NAME.part` and renames it when done, `1ST_READ.BIN` last, so a stopped unpack
    just starts again.
  - On the PC, Linux and MiSTer, once the game has started, a background thread reads the disc's files into memory
    (177 MB), like the arcade's ROM, so loads never wait on the disk. The system can take that memory back if it
    needs it. On the MiSTer, a CHD's unpacked pieces are kept and dropped when memory runs low. It doesn't change
    the game's timing or netplay. `MVC2_DC_HOLD=0` turns it off, and the CMake option `MVC2_DC_HOLD=OFF` builds
    without it.

If it finds one version, it runs that. If it finds both, it asks which to play, once, and saves the answer in
`mvc2.cfg` (`mode=arcade` or `mode=dc`). `--arcade` or `--dc` picks one for a single run. If it finds neither, the
window says what each version needs and where to put it; press Enter to look again.

Where it looks, first match wins:

1. a `FOLDER` on the command line (for the version `--arcade` or `--dc` picks, or for whichever version is in it);
2. `MVC2_ROM` or `MVC2_DC_DISC`;
3. `arcade =` or `dc =` in `mvc2.cfg`;
4. `roms/mvsc2` and `disc`.

`mvc2.cfg` is in the executable's folder, and folders named in it are relative to that folder too. Folders on the
command line or in environment variables are relative to the current folder. For example:

    # where each version's data is, and which to start when both are found
    arcade = D:/games/mvsc2
    dc = D:/games/mvc2-disc
    mode = dc
    render = exact

F9 switches to the other version while playing, if its data was found too. It's a fresh start, exactly as if you'd
started that version from the command line.
