# MiSTer

The game runs as ARM software on the DE10-Nano and draws through the user's own Pinedra GPU core and its OpenGL
driver. We ship neither. Sound goes to `/dev/MrAudio`. MiSTer_MVC2, a build of Main_MiSTer, starts the game in place
of the Pinedra core's menu and keeps the OSD and pads working.

- The pads, and the first start's unpack progress on the OSD, are shared through `/dev/shm/mvc2-joy`
  (`agpl/wrapper/mvc2_joy_shm.h`). The game runs as `/media/fat/games/mvc2/mvc2-pinedra` and logs to
  `games/mvc2/logs/`.
- `build-hps.sh` builds MiSTer_MVC2 in Main_MiSTer's own toolchain container (Docker), into `build/mister` or
  `$MISTER_BUILD`.
- `package.sh VERSION OUTDIR` makes the user's package: `mvc2-mister-VERSION.tar.gz` (files under `/media/fat`, with
  a SHA-256 manifest) and `mvc2_setup.sh`, which installs it from the Scripts menu (see MISTER.md).
  `MVC2_FAT=DIR` installs into a scratch folder for testing.
- `build.sh VERSION OUTDIR` is the release build (what CI runs): the game in `Dockerfile`'s toolchain, then the two
  above.
- The front end and drawing code (`FRONT_SOURCES`) can be built with profile-guided optimisation (CMake's
  `MVC2_PGO`). It's `use` when `port/mister/pgo/` exists, which the repo doesn't keep. It saves about 6% of the
  drawing time in the character select at 800 MHz. To make a profile:
  1. Build with `-DMVC2_PGO=generate`.
  2. On the MiSTer, play from the title through a character select and a fight. With `MVC2_FRAMES` set, it ends by
     itself and writes the profile to `/tmp/mvc2pgo` (or `MVC2_PGO_DIR`).
  3. Copy those files into `port/mister/pgo/` in a build folder with the same name.

  The game's own modules are built without a profile.
