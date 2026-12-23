# Marvel vs. Capcom 2 - NAOMI and Dreamcast program source

**AI Disclosure**:
Yes, this used Claude.
The names in here are Capcom's wherever they could be found, so blame them for `shl1a_06.c` etc.

## What this is

This is the source code of *Marvel vs. Capcom 2: New Age of Heroes*, decompiled from two releases: the NAOMI arcade
cartridge (MAME set `mvsc2`) and the Dreamcast disc. One source tree builds both, and each build comes out byte for
byte the same as what shipped:

    epr-23085a.ic11   4,194,304 bytes   sha1 f58c31b245fc33fa541f9f074548402a63f7c3d3   the arcade's program ROM
    1ST_READ.BIN      1,809,817 bytes   sha1 b0c3604e3494b12f751793a74fc9b494ed67a30c   the Dreamcast disc's program

The machine code has been turned back into C, plus SH-4 assembler where the original was assembler (the SH-4 is the
CPU in both machines). So you can read it and change it. Most files are shared. Where the Dreamcast is different, the
file uses `#ifdef TARGET_DC`.

The same C runs elsewhere too. `ports/` builds it into PC, 3DS, PSP and MiSTer versions of the game, which play from
your own ROM set or disc.

For a tour of how the game works (the frame loop, inputs, special moves, hit boxes, damage), see
`docs/HOW_THE_GAME_WORKS.md`.

## Choose your version

Byte-exact builds of the original:

- Export arcade cartridge, MAME set `mvsc2`: [Building](#building)
- US arcade cartridge, MAME set `mvsc2u`: [The US arcade version](#the-us-arcade-version)
- Dreamcast USA disc: [The Dreamcast version](#the-dreamcast-version)

These need Windows, Hitachi's compiler and Sega's SDK libraries. We can't include any of them here, so the sections
below say where to get them.

Ports, which play the game on other machines:

- PC (Windows and Linux): [ports/README.md](ports/README.md)
- Nintendo 3DS: [ports/3DS.md](ports/3DS.md). Both versions run at full speed (60 fps) on every 3DS and 2DS,
  including the original models.
- PSP: [ports/PSP.md](ports/PSP.md), the Dreamcast version.
- MiSTer: [ports/MISTER.md](ports/MISTER.md), both versions. It draws with the Pinedra GPU core, so install that
  first ([Pinedra GPU on Patreon](https://www.patreon.com/pinedragpu/posts/pinedra-gpu-for-175129847)).

The ports need GCC, CMake, Python 3 and SDL3 (or devkitPro for the 3DS, pspdev for the PSP, Docker for the MiSTer).
The [releases](https://github.com/gibletto/mvc2-naomi-dc/releases) have ready-to-play builds.

You can play other people online too, from a lobby inside the game (Windows, Linux and MiSTer).
[ports/NETPLAY.md](ports/NETPLAY.md) shows how, with pictures.

## Building

The arcade build uses the original toolchain (Hitachi's SHC 5.1 Release 08, asmsh 4.0, lnk 6.0A and elf2bin) and
Sega's NAOMI libraries. Every routine comes out as the arcade's exact bytes, and the output is the cartridge's program
ROM, `epr-23085a.ic11`.

That ROM holds two programs, the game and the operator's test menu, plus the fighting data for all 59 characters
(moves, hit boxes, how the computer plays). All of that is built from this source. The graphics, models and sound live
in the cartridge's other ROMs and aren't part of this.

You need Windows (the compiler tools are Win32 programs), Python 3, your own ROM, and two zips from Sega's NAOMI SDK.
The Internet Archive has the SDK as the item `NaomiSDK`:

- `archive/hitachi/pcv51r08.zip` - the compiler, sha1 104e78c75f83a70b023850daa1ea3b729e852ab2
- `archive/naomi/libwin.zip` - Sega's libraries, sha1 a8723959364f9793d0185a73889d64706108b2d1

Then:

1. Put your `epr-23085a.ic11` (or the whole `mvsc2.zip`) in `rom/`.
2. Unpack the two zips and tell the build where they are. `SHC` is the compiler's `bin` folder. `SDK_LIBS` is four
   library folders, in this order:

       set SHC=C:\pcv51r08\bin
       set SDK_LIBS=C:\libwin\lib\zero;C:\libwin\lib;C:\libwin\libsrc\libjamma\zero;C:\pcv51r08\lib

3. Run `build.bat` (or `make`).

The build writes `build/epr-23085a.ic11` and tells you whether its SHA-1 matches the arcade ROM.

A few things aren't in this source, so the build takes them from your ROM first (`tools/mvc2rom.py`):

- seven model files the game never reads
- 16 KB inside the test program that no build can produce. The linker leaves these blocks alone, so the ROM has
  whatever was on Capcom's disk at the time: bits of older builds
- 8 KB of Z80 code. The NAOMI has a small chip (315-6149) between the game and the cabinet's controls and coin slots,
  with a Z80 inside. It has no program until the game sends it one, so Sega's library carries the Z80 program as a
  block of data and uploads it at start-up. It's Sega's code and it isn't SH-4, so it isn't decompiled here

It has to be these exact versions of the compiler and libraries. Sega's libraries are part of the program, and most of
their modules link straight from `libwin.zip`. Where the zip only has a newer version of a module than the one Capcom
linked, that module is built from `src/lib`.

## The US arcade version

The same source also builds the US cartridge's program ROM (MAME set `mvsc2u`):

    epr-23062a.ic22   4,194,304 bytes   sha1 877ba02c92082567280afcb1ae40b3bbfc8a63e8

The game is the same, but the cartridge isn't. The US one is Sega's M2 ROM board, and the export one is the M1 board,
which reads data differently. So the routines that read files from the ROM (`src/am_load.c`, `src/tex_load.c`), the
test menu's ROM board test and the ROM header are different, marked with `#if ROM_BOARD == 2`.

Put your `epr-23062a.ic22` (or the whole `mvsc2u.zip`) in `rom/` and run `build.bat us` (or `make us`), with the same
`SHC` and `SDK_LIBS` as above. The build writes `build/epr-23062a.ic22` and checks its SHA-1. Like the export build, it
first takes the same kinds of pieces from your ROM.

## The Dreamcast version

The same source also builds the Dreamcast version: the USA disc's main program, plus the character code, which the
disc keeps in separate files. It's the same game with a home menu around it: options, a training mode, a shop that
sells the extra characters and colours for points, memory card saves, and a network lobby with a software keyboard.
Capcom built it from the arcade source in spring 2000, so most of the files are the arcade's.

Files that differ use `#ifdef TARGET_DC`. Where the disc changed between its own releases, they check the build date
(`#if BUILD_DATE >= 20000412`). Home-only files are in `src/dc`, and the Dreamcast's build of a Sega library module is
in `src/dc/lib`. Every routine comes out as the disc's exact bytes:

    1ST_READ.BIN    1,809,817 bytes   sha1 b0c3604e3494b12f751793a74fc9b494ed67a30c

and so do the 354 character files (`S_PL00A.BIN` and the rest). Each one is a character's code, linked for one of the
six places a fighter's code can be loaded. `dcovl.sha1` lists them.

To build it you need the arcade's two zips, plus two of Sega's Katana SDKs for the libraries only the Dreamcast has.
The Internet Archive item `dc_sdks` has them:

- "Sega Katana Development Software - Release 10.zip", sha1 6b063a04e543f851ace49e5aef49488e4d976ce4: `mdmapi.lib`, `modem.lib`,
  `nt_utl.lib` and `shinobi.lib`
- "Sega Katana Development Software - Release 9.zip", sha1 a8b0d630851bd90b39dceb65cd2957bd13208383: `cri_adxn.lib`

You need both: Release 10 has no `cri_adxn.lib`, and Release 9's Shinobi is a different build. Each zip holds a disc
image with an installer. Install them, then set `SDK_LIBS` to six folders in this order (the arcade's four, with
Release 10's library folder put in fourth and Release 9's at the end):

    set SDK_LIBS=C:\libwin\lib\zero;C:\libwin\lib;C:\libwin\libsrc\libjamma\zero;C:\KATANA\Lib;C:\pcv51r08\lib;C:\KATANA_R9\Lib

and run `build.bat dc` (or `make dc`). The build writes `build/mvc2dc.bin` and the character files in `build/ovl/`, and
checks their SHA-1s. It doesn't need anything from your disc.

Things worth knowing:

- **A module can be more than one file.** The compiler empties its constant pool at the end of each file. The disc's
  pools break at five places where one file never would, so the home game's SECRET FACTOR is six files
  (`src/dc/secret.c` and the rest).
- **A routine can be too big to optimise.** At about 256 branches in one routine, SHC gives up on it ("Function not
  optimized") and keeps every local in memory. `secret_factor_3_save` is one. It only matches with the same number of
  branches, so it uses `VM_NOP()`, a statement that makes no code. Capcom's source most likely had a macro there that
  was empty in this build.
- **Some fake matches are in the Dreamcast code.** A few routines only match with a statement that never runs
  (`if( 0 ) ... ;`, marked "left out of the build"). The compiler still counts what it reads and writes, so it can
  change which register a value gets. Nobody has found a more natural fix for these yet, so they're a good place to
  start contributing.

## Layout

    src/           game code, one file for each of Capcom's
    src/lib/       Sega library modules the SDK has no matching version of (see Sega's libraries)
    src/test/      the test menu's own code
    src/dc/        Dreamcast-only files (src/dc/lib: its builds of Sega's modules)
    data/          the characters' fighting data
    include/       headers, each complete on its own: player.h is the player's (pl_work.h has
                   PLAYER_WORK), work.h lists the globals, and a file's routines are declared
                   in its own header (hit.h for hit.c)
    docs/          HOW_THE_GAME_WORKS.md: a tour of the game's code
    mvc2.sub       link order and section addresses (mvc2test.sub for the test menu, mvc2u.sub and
                   mvc2utest.sub for the US cartridge, mvc2dc.sub for the Dreamcast)
    dcovl.sha1     SHA-1s of the Dreamcast character files
    functions.tsv  every routine in the game program: arcade address, size, name, file
    tools/         mvc2rom.py: reads your ROM; chrpack.py: packs the characters' data
    rom/           your ROM goes here
    symbols.txt    every named address in the arcade program (symbols_dc.txt: the Dreamcast's)
    pointers.tsv   the words in the arcade program that hold addresses, and those addresses
                   (pointers_dc.tsv: the Dreamcast's). A port needs these to load the program's data
    ports/         the PC, Linux, 3DS, PSP and MiSTer ports

A character's code is `src/s_plXX.c`, where XX is the character's number in hex (`s_pl00.c` is Ryu). Its fireballs
and other effects are in `shlXX_YY.c` and `plsXX_YY.c`, and its data is in `data/`.

## Names

Capcom left more than the game on the cartridge. The unused space in the ROMs still holds bits of whatever was on the
developers' PC when the images were made: a list of 215 source files, pages of a linker map with 532 symbols, the
compiler options, and scraps of C and assembler source. It's in every retail cartridge.

That's where the names here come from. Files named like the ones in that list (`s_pl02.c`, `shl05_00.c`, `pl_dmg.c`,
`game.c`, `flashing.c`) are Capcom's files. Routines, structs and fields from the map and the scraps (`PLAYER_WORK`,
`routine_2`, `pl_char_set`, `Rnd`) are Capcom's too. Everything else is named for what it does, in the same style. A
field we don't understand yet is called `unk_` plus its offset.

## Compiler

A different compiler version, or different options, can turn the same C into different machine code. The options
Capcom used were sitting in the ROM's unused space:

    -round=near -cpu=sh4 -fpu=single -endian=little -macsave=0 -pic=0 -optimize=1 -size -string=const -extra=a=400

`-extra=a=400` isn't in the manual. It makes the assembler stage put a `nop` after each `mov Rm,R0`. The game code has
3,325 of them.

With these options, all the C here compiles to the exact bytes: the arcade's 18,306 routines, the test menu, and the
Dreamcast's 18,991 routines. Nothing gets patched afterwards. The few assembler files (`.src`) were assembler to begin with: the start-up, the cache routines, a table,
and some of Sega's library modules.

Not every file saw the same headers. The machine code shows how each file thought a routine was declared, and for a few
routines the files disagree. Two dozen files pass `pl_char_set` its animation number as an `int`, and the rest as a
byte. Most likely a prototype changed during development and those files weren't recompiled. Such a file includes a
header with the older prototype (`include/pl_char_old.h` and the other `_old.h` files), or sets a switch before
`player.h` (`#define PL_HYPER_START_NEW`).

## Sega's libraries

This part is for anyone taking apart another NAOMI game.

A NAOMI game isn't just the game. Sega's libraries are linked in: Kamui2 (the graphics driver), Shinobi (the system
library the Dreamcast also had), the NAOMI libraries on top of them (`libnaomi`, `libnlobj`, `libspr`, `libam`,
`libjamma` and others), and the compiler's run-time library. In this game that's 301 modules.

Sega's NAOMI SDK is on the Internet Archive, and its libraries still link with the same linker. So the first thing to
try is not decompiling them at all: find each library module in the ROM and link Sega's object as is. Here 260 of the
301 modules come straight from `libwin.zip` and the compiler's zip, byte for byte. `mvc2.sub` names each one, for
example `libkamui2.lib(kmSetVertex_km2vtxlst_lib_)`.

The catch is the dates. The SDK's NAOMI libraries were built in August 2000. This game was built in February 2000 with
what Capcom had then. The libraries print their build dates, and those are still in the ROM:

    NAOMI LIBRARY Ver 0.9 AM R&D          Dec 22 1999
    NLOBJPUT Ver 0.99                     Dec 17 1999
    libspr Ver 0.2                        Dec 16 1999
    nlam Ver 1.00                         Nov 08 1999
    syChain Ver 1.50am, syHw Ver 1.07am   Nov 09 1999
    libintr Ver 1.051                     Oct 28 1999

Search your own ROM for `Build:` and `Ver` and you'll know which libraries you have before you start.

Where the SDK's module is newer than the ROM's, it doesn't match, and there's no older SDK to take it from. Those 41
modules were decompiled like the game was, and they're in `src/lib`, one folder per library. They build to the ROM's
exact bytes too. If your game is from around the same months, they may be the very modules you're missing.

Things that should hold for other games too:

- **Each library has its own compiler options**, and they aren't the game's. Sega built most of the NAOMI libraries
  with `-round=zero -align16 -division=cpu`, where Capcom used `-round=nearest`. The options are in
  `src/lib/LIBRARY/options`. A few modules differ again and have their own `MODULE.options` file: `nlmath` and
  `nlproj` need `-round=nearest`, or constants like `0.001f` come out one bit low.
- **Shinobi and Kamui2 use their own section names**, `-section=p=PSG,c=CSG,d=DSG,b=BSG`. That's why the linker map
  groups them apart from the game's `P`, `C`, `D` and `B`.
- **Kamui2 was built with `-extra=a=800`**, another option that isn't in the manual. It aligns code to 32 bytes and
  puts each routine's constants on the next 32-byte line. Every Kamui2 object looks like that. Capcom's own
  `-extra=a=400` is its neighbour. Two of Shinobi's modules (`kdapi_`, `mpapi_`) were built with
  `-optimize=0 -speed`.
- **The zip has two builds of each library**, `lib` and `lib/zero`. Some modules match one and some the other, so the
  link takes each module from whichever has the ROM's bytes.
- **Some modules were assembler to begin with.** Seven of `libnlobj`'s (the vertex and model code) are assembler in
  the objects, and are `.src` files here. A few C modules have routines written with `#pragma inline_asm` (the `ftrv`
  matrix code in `nlproj`, the interrupt mask in Shinobi's `syIntCtrl_`). The compiler can't build those straight to
  an object. It writes assembler source (`-code=asmcode`) and the assembler finishes the job. The Makefile does it
  that way.
- **`#pragma aligndata8( names )`** is another thing the manual leaves out. It puts the named variables on 8-byte
  boundaries, like Sega's matrix globals. There's an `aligndata32` too.
- **`libjamma` is the one library the SDK has source for** (`libsrc/libjamma`). The three modules here follow it,
  changed where the ROM's older version differs.

The compiler's run-time library (`sh4nlfzn.lib`: division, block moves, `sprintf` and so on) links straight from the
compiler's zip, except for two small modules.

## Contributing

This is an exact byte match, so every change has to keep the match. Build, and check that the SHA-1 line still says the
ROM is the arcade's. For a file the Dreamcast shares, check that `build.bat dc` still matches the disc too. The ports
build from the same files, and GitHub's Build workflow checks that they still do.

Good contributions improve or explain the code: a better name, a field worked out, a clearer way to write a routine
that still compiles to the same bytes.

A "fake" match is source that builds the right bytes but probably isn't what Capcom wrote: an odd loop, an assignment
in a strange place, a local that's never used. The compiler is sensitive to things like that, and some routines only
match with them. Changes should bring their number down or explain them, with evidence or better code.

## License

GNU Affero General Public License v3.0 (`LICENSE`). `NOTICE.md` lists what the license doesn't cover, and
`ports/NOTICE.md` what the ports take from elsewhere.
