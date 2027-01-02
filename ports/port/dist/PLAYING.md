# Marvel vs. Capcom 2: playing

`mvc2.exe` runs the arcade game or the Dreamcast version. `mvc2dc.exe` runs only the Dreamcast one. On Linux the
`.AppImage` runs both. No game data comes with it.

## The game's data

- **Arcade:** MAME's `mvsc2.zip` in `roms/mvsc2` next to the executable (or its files, unzipped there). The first
  start unpacks the zip into `roms/mvsc2/mvsc2.bin` (136 MB).
- **Dreamcast:** your own USA disc in `disc`, as an image or as its files:
  - a `.chd`;
  - a `.gdi` with its track files;
  - a `.cue` with its `.bin` tracks (Redump's set);
  - an `.iso` of track 3, or track 3's `.bin` on its own;
  - or the files already extracted (`1ST_READ.BIN` and the rest).

  A CHD's files are unpacked into `disc` on the first start (210 MB), with a progress bar, and you can delete the CHD
  after. The others are read as they are, so keep them.

You can use other folders by setting `arcade = ...` and `dc = ...` in `mvc2.cfg`, or on the command line
(`mvc2 --dc D:\games\mvc2-disc`). If it finds both versions, it asks which to play, once. If something's missing, it
tells you what and where. Put it there and press Enter.

## Keys

|                 | Player 1        | Player 2        |
|-----------------|-----------------|-----------------|
| move            | arrows          | I J K L         |
| punch (L, H)    | A S             | R T             |
| assist 1        | D               | Y               |
| kick (L, H)     | Z X             | F G             |
| assist 2        | C               | H               |
| start           | 1               | 2               |

5 is coin, 9 is service.

- **F1** (or Back with the right shoulder held, or both sticks clicked in): the menu, on five pages (Tab or a shoulder button turns the page).
  The mouse works too: click a tab or a row, click a value to change it (the `<` goes back, a right click too), or
  turn the wheel over it. Escape closes.
  - CONTROLS: press Enter on a control, then press the key or button you want for it, and then for each control
    below it in turn, down to COIN. F2 skips one, Escape or F1 finishes. On a pad, hold Back until the row says
    SKIP, or Start until it says FINISH, and let go (a quick press sets them like any other button). Delete puts a
    control back to its default.
  - SETTINGS: the menus' language, UNLOCK ALL, REGION, the test menu, a restart and REMIND ME (UNLOCK ALL and REGION wait for
    a restart, so they have a `*`).
  - DISPLAY: the renderer, picture, sprites, HUD, PALETTES (custom colours) and full screen, and the game's speed
    (RATE), VSYNC and VRR, all working right away.
  - SOUND: the volume, where the sound goes, your own songs and, on Windows, the output's mode.
  - NETPLAY: see Netplay below.
- **F5** in the menu, or Y on a pad: English or Japanese menus (日本語 / English). The label at the top right does the
  same. The menus start in your computer's language; `menu_language` in `mvc2.cfg` keeps your choice (`en`, `ja` or
  `auto`). On the MiSTer they start in English, and it's button 3 in the lobby.
- **F2:** the arcade's test menu, with its game data and settings (difficulty, timer, free play and so on). Arrows
  choose, Enter sets, Escape goes back. SAVE & EXIT keeps them for the next game.
- **F3:** frame times. In a netplay match it changes what shows at the top instead: nothing, names, names and ping, or
  all.
- **F4:** custom colours: everyone's, only yours, or none. See [Custom colours](#custom-colours).
- **P** or **Pause:** pause, and again to carry on. P only works if no control uses it. Not in netplay.
- **F9:** switch between the arcade and the Dreamcast.
- **F10:** scaling (aspect, integer, stretch). **F11** or **Alt+Enter:** full screen.
- **Escape:** quit.

Controllers: the first one plugged in is player 1, the second is player 2.

| Button                 |                    |
|------------------------|--------------------|
| d-pad, left stick      | move               |
| West (X), North (Y)    | light, heavy punch |
| South (A), East (B)    | light, heavy kick  |
| left or right shoulder | assist 1           |
| left or right trigger  | assist 2           |
| Start                  | start              |
| Back                   | coin               |

## Settings

F1 changes the picture while you play. `mvc2.cfg` next to the executable keeps every setting, with notes on each.

### Renderer (`renderer`)

- **GPU** (`gpu`, the default): your graphics card draws the game bigger than the arcade's 640 by 480, so 3D stages,
  polygons and effects look sharp at your screen's resolution. Needs Vulkan or Direct3D 12.
- **GL** (`gl`): for older cards without those. OpenGL 2.1 is enough. It also draws bigger, but has no aa, sprites
  or HUD settings. The game switches to it by itself if the GPU renderer can't start.
- **Soft** (`soft`): the CPU draws the arcade's own 640 by 480, like the board did. For a PC whose graphics card
  can't run the game. The game switches to it by itself if neither of the others starts.

F1's RENDERER row shows which one is drawing, and cycles through GPU, GL and SOFT.

### Picture, on GPU or GL (`resolution`, `aa`)

The game is drawn at a whole multiple of 640 by 480, then scaled down to fit the window. F1's PICTURE row shows the
size it's drawing at. Each step up draws more pixels, so on a slower card stay at **auto**.

| F1               | mvc2.cfg            | drawn at, full screen at 1080p | at 4K (2160p)  |
|------------------|---------------------|--------------------------------|----------------|
| auto             | `resolution = auto` | 1920 by 1440                   | 3200 by 2400   |
| auto, aa 2x      | `aa = 2`            | 3200 by 2400                   | 5760 by 4320   |
| auto, aa 3x      | `aa = 3`            | 4480 by 3360                   | 7680 by 5760   |
| auto, aa 4x      | `aa = 4`            | 5760 by 4320                   | 7680 by 5760   |
| 4.2x             | `resolution = 4.2`  | 2688 by 2016                   | 2688 by 2016   |
| 1x, the arcade's | `resolution = 1`    | 640 by 480                     | 640 by 480     |

aa smooths edges by drawing even bigger, up to 7680 by 5760 (12 times). `resolution` takes any multiple from 1 to 12.
GL draws at the same sizes, without aa. On a slow card, `resolution = 1` is the lightest.

### Picture, in software (`render`)

| F1           | mvc2.cfg             | what it does                                                  | time per frame |
|--------------|----------------------|---------------------------------------------------------------|----------------|
| exact        | `render = exact`     | every pixel as the arcade's PowerVR2 draws it                 | all of it      |
| fast         | `render = fast`      | nearest texel, no texture smoothing                           | about 3/4      |
| lite+fast    | `render = lite+fast` | fast, drawn with integers: very close to exact, a bit quicker | about 2/3      |
| fast+half    | `render = fast+half` | drawn at 320 by 240, each pixel shown as four; small text blurs | about 1/4    |

`mvc2.cfg` also takes `lite` on its own (keeps texture smoothing), `half`, `nofog` (no fog) and `nosort` (see-through
effects aren't sorted per pixel). It draws on all your CPU's cores.

### Sprites (`sprites`, GPU only)

How the characters and other flat pictures look when drawn bigger:

- **sharp** (default): characters keep crisp pixels at any size.
- **smooth**: pixels smoothed.
- **pixel**: no smoothing at all.
- **arcade**: the arcade's own filtering.
- **texel**: the characters' own pixels, all the same size. With `scale = integer` (the default full screen on a 4K
  screen), the game is shown pixel for pixel at 2688 by 2016. `texel_grid = shared` (the default) puts every sprite
  on one grid, so a character's parts meet with no slivers. `object` gives each sprite its own grid.

### HUD (`hud`, GPU only)

The timer, gauges, words and menus:

- **arcade** (default): in the arcade's own pixels.
- **smooth**: smoothed.
- **sharp**: drawn like the sprites.

### The window

- **Scaling:** F10, or `scale`:
  - **aspect**: as big as fits, at 4:3.
  - **integer**: whole multiples only, pixel exact.
  - **stretch**: fills the window.
- **Full screen:** F1's FULL SCREEN, or `fullscreen`:
  - **off** (default): a window.
  - **desktop**: the whole screen, at your desktop's resolution and refresh rate.
  - **exclusive**: the whole screen in the game's own display mode, for the least delay. It keeps your desktop's
    resolution and picks the highest refresh rate that's a whole multiple of 60 (240 or 120 Hz, else 60).
    `refresh = 60` asks for 60 Hz. Alt+Tab gives the desktop its own mode back. On Wayland you get desktop instead.
  - With variable refresh (G-Sync, FreeSync) on, the display follows the game's frame rate (`rate`). Without it,
    each frame is shown for the same number of refreshes, with the game running a hair faster (60.02 at 240 Hz) so
    none is shown longer. `vrr = auto` asks NVIDIA's driver. On other cards, set `vrr = off` for a display without
    variable refresh (or with it turned off), and `on` for one with it. F1's VRR sets it too.
- **F11** or **Alt+Enter** toggles full screen, using the kind you picked last (saved as `fullscreen_kind`).
- **Speed:** F1's RATE, or `rate` in `mvc2.cfg`: `arcade`, `arcade15`, `dc` (the default) or a number from 57 to
  61. The Dreamcast version has its own, `dc_rate`, which F1's RATE sets there; until it's set, it plays at `rate`
  too. It can't be changed during netplay. See
  [As the arcade](#as-the-arcade) below.
- **Sound output:** F1's OUTPUT, or `audio_device`, by name. On Windows the game shares the output by default; MODE
  (`audio_exclusive = on`) takes it for the game alone, for the least delay. See [As the arcade](#as-the-arcade).
- **Volume:** F1's VOLUME, or `volume`, from 0 (off) to 100 (the default). In exclusive mode some sound cards
  ignore Windows' volume, so turn the game down here.
- **Your own songs:** F1's YOUR SONGS (`music = off` turns them off) and SONG VOLUME (`music_volume`, 0 to 200, 100
  by default). See [Your own songs](#your-own-songs).

### Unlock

`unlock = all` lets you pick every character, colour and stage. Your saves only keep what you really unlocked, but
games played this way still count in the records.

### Region

`region` sets the arcade board's country: `usa` (the default), `japan`, `export`, `korea` or `australia`. The
Japanese board has its own unlock order, its own CPU difficulty curve, and some different names and pictures. Each
country has its own warning screen. Changing it resets the test menu's settings to that country's defaults. It's in
the F1 menu's SETTINGS page, the MiSTer's Game settings and the 3DS's REGION button too. The
Dreamcast version is always the USA disc.

### OSC output (`osc`)

`osc = HOST:PORT` (or `osc = HOST` for port 9000) sends the fight's state over the network as OSC, for a scoreboard,
stage lights or visuals on another program or machine. It sends each team's characters, their vital and red vital,
who's on point, the hyper combo gauge and hypers, the combo count, the clock and the winner. It's off by default and
costs nothing while off. OSC.md in the source lists the messages.

### The log

Each run writes `mvc2.log` next to the game: the data it found, the renderer, the sound output, the controllers, and
why it stopped if it does. The run before is kept as `mvc2.old.log`. Nothing needs turning on.

- **Slowdown:** a minute with any late frames gets a line saying how many and the worst one, and the exit adds a
  summary of the whole run.
- **Freezes:** if the game stops for 5 seconds or more, the log says where it was stuck.
- **Crashes:** the log says where, and `mvc2-crash.dmp` is written next to it.

Attach `mvc2.log` (and `mvc2-crash.dmp`, if there is one) to a bug report. If you've started the game again since,
send `mvc2.old.log` instead.

`console = yes` (Windows) also opens a console window showing the log as it's written. Off by default.

`log = off` writes no log and no crash dump, and leaves the old ones as they are. Saves and settings are still saved.
For one run, set `MVC2_LOG=off` instead. Turn it back on before you report a bug.

## As the arcade

The closest the PC gets to a cabinet, in `mvc2.cfg`:

```
rate = arcade
fullscreen = exclusive
vrr = on
renderer = gpu
sprites = texel
scale = integer
resolution = 4.2
# your sound card's own output, as F1's OUTPUT or the log names it
audio_device = Speakers
audio_exclusive = on
```

- **Speed.** The NAOMI board runs a little slower than the Dreamcast. `arcade` (59.79 fps) is the board on a
  cabinet's 31 kHz VGA monitor. `arcade15` (59.01 fps) is the board at 15 kHz. `dc` (59.94 fps) is the Dreamcast's,
  and the default. The sound is made at the same rate, never stretched.
- **Every frame shown once.** Exclusive full screen with `vrr = on` on a G-Sync or FreeSync display shows each frame
  as it comes. A fixed 60 Hz display keeps the speed but shows a frame twice now and then (`vsync = off` tears
  instead).
- **The board's pixels.** `sprites = texel` with `scale = integer` draws the characters' own pixels evenly. At
  `resolution = 4.2` the picture is 2688 by 2016 on a 4K display, and each pixel of a character is 7 by 9 screen
  pixels.
- **Sound on time.** Exclusive mode (`audio_exclusive = on`; off, sharing the output, is the default) gets the sound out faster than Windows'
  mixer: about 30 ms instead of 90 on one test card. Pick your sound card's own output in F1's OUTPUT and check
  MODE says EXCLUSIVE. A virtual device (like an ASIO host's virtual input) adds its own buffer, enough to hear
  the sound lag behind the picture. Exclusive mode mutes other programs on that output while the game has it. If it's
  refused, or the log says the output is "in use", another program has it, or an ASIO host is running it at another
  sample rate. Fix that by setting the output's format to that rate, such as 44100 Hz (Windows Sound settings, the
  output's Properties, Advanced).

## Netplay

[This guide](https://github.com/gibletto/mvc2-naomi-dc/blob/main/ports/NETPLAY.md) shows how to
play online, with pictures. The details are below.

Two players over a LAN or the internet ([GekkoNet](https://github.com/HeatXD/GekkoNet)), each using their own
player 1 controls. Both need the same release and the data for the version the host plays. Both start from the
game's defaults, with no saves read or written, and use the host's unlock, speed and free play settings. F1, F2, F9 and
pause are off while playing. Escape leaves.

A New 3DS or New 2DS XL can play too, from its bottom screen's NETPLAY button (see its `3DS.md`).

Matches from **Play online** go through our relay, so the other player can't see your IP address. In every other kind of
match they can, so only play those with people you trust, or use a relay of your own (below).

**From the game:** F1, then Tab to the **NETPLAY** page:

- **Play online:** the lobby, where you find someone to play. The first time, scan the QR code or open the address shown,
  and sign in. You see everyone who's there and whether they're hosting, idle, busy or playing. Join someone who's
  hosting, challenge someone who's idle, or host a game and keep playing while you wait. When someone wants to play, you
  choose **Play** or **Not now**. The pings by each player are guesses from where you both are: through the
  relay, then direct in brackets. The real one shows in the match. After a match you're both back in the lobby. If a player's version isn't yours, pick them to see which of
  you needs to update.
  - Turn **Challenges** off to show as busy. If you turn someone down, they have to wait before asking again. You can also
    ignore them, for this session or forever, when they ask or by picking them in the list.
  - **Connection** is how your matches connect. **Relay** hides your IP address. **Direct** can have a lower ping, but you
    can see each other's IP address, and it's only used when you've both chosen it. When direct would be much faster,
    you can also pick **Join direct** for that match alone, and the other player picks **Play direct** or **Play by
    relay**. If the relay is ever off, the game
    asks you both if you'd like to play directly instead, and only goes ahead if you both say yes.
- **Private lobby:** in the lobby, pick **Private lobby** to make one, and give your friends its code. They pick
  **Private lobby** too and put the code in. Only the players in it see each other, and you stay in it between matches
  until you leave. If you made it, you can also kick a player from it: pick them in the list. A code is also a combo
  of eight moves, like up, up, down, HK: pick **Enter a combo** and do it with the buttons you play with. On a PC,
  Ctrl+C copies both and Ctrl+V pastes either. It closes ten minutes after everyone's gone, or after two hours with no
  match and nobody new. Its games aren't listed on the website: only the two who played can see them, on their
  account's **Your matches** page.
- **Watch:** matches being played have a small TV beside them. Pick one and choose **Watch**. It runs a few seconds
  behind the players. **Replays** lists finished matches, and left and right pick which game to start from. Start pauses,
  Left and Right move 10 seconds, and holding Start goes back to the beginning. Hold Down to leave. Turn **Spectators**
  off if you don't want to be watched: both players have to allow it.
- **Your sign-in** is in `lobby.key` next to the game. Don't share that file, or a copy of the folder with it in.
- **Game stats:** fights you finish from **Play online** are listed on the lobby's website: who played, who won, both
  teams with their assists and life left, the time left and the longest combos. The player you fought always sees your
  name. Only game stats and your player name are shown, never your email or anything private. You choose whether to show
  your name when you sign up, and you can change it on your account page. If you don't, you're "Anonymous".
- **Host:** the game waits for the other player, showing your code. Ctrl+C (or Y on a pad) copies it.
  Send it to them. On the same network they don't need it.
- **Join on this network:** joins the first game hosted on your network.
- **Join with code or IP:** type or paste (Ctrl+V) the host's code, or an `IP:PORT`, then press Enter. On a pad,
  press A and build the code one character at a time with up and down. If you copied a code before opening the
  page, it's filled in for you.
- **Game type:** with **Rematch**, a match you host asks you both for a rematch on the win screen. If you both say yes, the
  next fight starts right away with the same teams. If one of you says no, the game goes on as usual. **Normal** never
  asks. It's `net_game` in `mvc2.cfg`, `normal` or `rematch`.
- **Speed:** a match you host is set to **Turbo 1**, with no speed screen. **Free** brings the speed screen back. It's
  `net_speed` in `mvc2.cfg`, `turbo` or `free`.
- **Mode** and **Delay:** leave them on Rollback and Auto, which suit a LAN, a good connection and a far one. See
  "The feel" below. They're kept in `mvc2.cfg` as `net_mode` and `net_delay`.
- **Show stats:** each player's name and connection, at the top of the screen: none, names, names and ping, or all. F3
  goes through them during a match. The ping is green up to 60 ms, yellow up to 120 and red above that. `R` is how many
  frames rollback just had to guess, and `D` is the input delay in frames.

If a router blocks the joining side, their screen shows a code of their own. The host pastes it into **Their code**
on their screen, and then both routers let the other side in.

**From the command line** (a shortcut, a launcher or a chat bot's link; on Linux, use the AppImage instead of
`mvc2`):

- `mvc2 --host` (or `--host PORT`) hosts.
- `mvc2 --join CODE`, `mvc2 --join IP:PORT` or `mvc2 --join lan` joins.
- `mvc2 mvc2://join/CODE`: opens the F1 menu's NETPLAY tab with the code filled in. Press Enter to join.
- `mvc2 mvc2://lobby`: opens the online lobby. `mvc2://lobby/CODE` opens a private one.
- `mvc2 mvc2://watch/CODE`: watches a match or its replay.
- `mvc2 --replay FILE`: plays a replay file. You can also drop the file on the game.

**Links on web pages:** turn on **Web links** in F1's NETPLAY tab, and `mvc2://` links open this copy of the game. It's
off until you turn it on. A link only opens the lobby, fills in a code or shows a match to watch. It never joins or starts a match for you.
On Linux it needs the AppImage. If you move the game to another folder, turn it on again there.

**In `mvc2.cfg`**, for a machine that should always host or join, and for the mode and delay:

- **On a LAN:** one side sets `net_host = 7000` (or starts `mvc2 --host 7000`), the other sets `net_join = lan`. The
  joining side finds the host by itself.
- **Over the internet, with a code:** the host asks a STUN server for its public address (`stun.l.google.com`,
  unless `net_stun` names another), then shows a code like `600010-302N4H-MASW94`. The other player sets
  `net_join = 600010-302N4H-MASW94`. If the host's router won't let them in, the joining side shows its own code.
  The host enters it on their screen (or sets `net_peer =` that code and restarts, when its own code is new), and
  then both routers let the other side in.
  A code holds your public address and a key that's new each time you host. Only someone with the code can join you
  from the internet, so give it only to the player you mean to play, and keep it off your stream. `net_stun = off`
  asks no server.
- **Over the internet, by address:** the host forwards its UDP port on the router and sets `net_open = on`. That lets
  anyone who finds the port join. The other player sets `net_join = 203.0.113.10:7000`. On a LAN or a VPN (Radmin,
  Hamachi), an address needs neither.
- **Through a relay, so neither player sees the other's address:** the host sets `net_relay =` a relay's address
  (`relay.example.org:7100`, someone's server running `mvc2-relay`). The host's code then points at the relay, and
  the other player joins with it like any code. A relay also gets through routers that block a direct game.
  To run one on a 64-bit Linux server: grab `mvc2-relay-linux-x86_64` from the release page (one file, no
  dependencies), run `./mvc2-relay`, and open UDP port 7100 and ports 40000-40999 to it. `./mvc2-relay --help` covers
  other ports and limits.

More settings: `net_watch = off` means nobody can watch your lobby matches, live or after. `replays = on` keeps each
netplay match as a small file in the `replays` folder beside the game. `net_challenges = off` means nobody in the lobby can challenge you unless you host, and `net_stats` is
what shows at the top of a match, `off`, `names`, `ping` (names and ping) or `all` (the default).

Everything after the handshake is encrypted, with keys made for that session. The code's key goes into them, so
only someone with the code can join or listen in. If the two games ever go out of step (a different build, or a
cheat changing one side's memory), the match stops and says so. At the end, the screen shows how often the other
side's input stopped for a tenth of a second or more, which points to a bad connection or a lag switch.

The feel:

- **Rollback** (the default on PC, Linux and MiSTer): `net_delay` frames of input delay, and up to `net_prediction`
  frames (8) played ahead of the other side's input, then fixed when it arrives. Each side keeps its own delay: more
  delay means fewer corrections on your own screen, and the other player's game is the same either way.
  `net_delay = auto` (the default) picks it from the ping as the session starts and again as each match starts,
  and keeps it for the match: enough for the trip, its jitter and 4 ms to spare, up to `net_delay_most` (2, or 3 on
  a screen of 120 Hz or more, which shows each frame sooner). What the ping needs past that is rolled back.
  `auto_delay` (Auto, prefer delay) goes up to 6 frames, enough to cover a long trip: the game feels heavier, but
  there are far fewer corrections. `auto_rollback` (Auto, prefer rollback) stays at 1: snappier, but on a long trip
  the characters jump more when they're corrected. A number from 0 to 10 keeps it fixed.
  **If the other player seems to teleport** (Magneto's dashes show it most), raise your own delay: Auto (prefer
  delay). More delay, less teleporting, and it only changes your side. A frame of delay for each 33 ms of ping
  takes it away completely.
- **Delay-based** (`net_mode = delay`, and always against a 3DS or PSP): each frame waits for the other side's
  input, and nothing is ever replayed. The delay is at least what the ping needs.

The two sides play the lower of their settings: if one plays delay-based, both do, with the longer delay. The
smaller prediction wins, and both run at the slower side's frame rate. A button pressed while the game holds a frame
or waits on a late packet counts in the next frame instead of being lost.

**A LAN tournament:** go wired, with both sides on delay-based and one frame of delay (`net_mode = delay`,
`net_delay = 1`). On a wired LAN the inputs arrive within a few milliseconds, so nothing is ever replayed, and a late
packet holds both screens for a frame rather than redrawing something both players already saw. `net_delay = 0` adds
no latency on top of the board's own, but makes each frame wait for the other side's input.

## Updates

On PC and Linux, the game checks GitHub for a newer release each time it starts. If there is one, it asks: UPDATE NOW, LATER, or DON'T REMIND ME. F1 also shows it at the top right on every tab, with UPDATE NOW,
whatever you picked. Press up from a tab's top row to reach it, or click it.

UPDATE NOW downloads the release, checks its signature, installs it over this copy, and restarts the game. Your
settings, saves, ROMs and disc stay as they are. If anything goes wrong, nothing is changed. The signature is made
with a key that only the maintainer holds, not GitHub, so a package changed on GitHub after it was signed won't
install.

The game can't update itself in a folder it can't write to, or on Linux when it isn't run from its AppImage. Then
UPDATE NOW offers the releases page instead.

- F1's CHECK NOW, under SETTINGS, looks for a newer release straight away.
- F1's REMIND ME (or `update_remind = off` in `mvc2.cfg`) turns off the question at the start. F1 still shows a new
  release.
- Release candidates (versions ending in `-rc1` and so on) aren't offered. They're on the releases page.
- `update_check = off` stops the check at the start. CHECK NOW still works. A check asks GitHub over HTTPS, so
  GitHub sees your IP address, as with any web page. On Linux it uses the system's libcurl (`libcurl.so.4`); without it there's no check.

## Sound

The game's own sound driver runs on an emulated ARM7 and DSP, and the port decodes the Dreamcast's ADX music.
`MVC2_SOUND=0` turns sound off and `MVC2_WAV=file` records it.

### Your own songs

Put Ogg Vorbis files in the `music` folder next to the executable, named after the song they replace: `SELC.ogg` is
the character select, `S010.ogg` the desert. `MUSIC.txt` has every name. They play in both versions. Songs you
have no file for stay the game's own, and packs made for the Steam collection (`.sngw`) work as they are.

A song starts again from the top when it ends. The tags `LoopStart` and `LoopEnd` (or `LOOPSTART` and `LOOPLENGTH`),
counted in samples, make it repeat just that part. Restart the game after adding songs.

Online, only you hear them. If a file can't be played, the log names it and you hear the game's own song.

## Custom colours

You can give the fighters your own colours on Windows, Linux and the MiSTer, in both versions.

1. Find or make a PNG of the fighter in the colours you want. It has to be an indexed PNG, which carries its own list
   of colours. PalMod saves these, and so do most galleries. Save the original picture, not a screenshot or a preview.
2. Put it in a folder named `palettes`, next to the executable.
3. Name it after the fighter and the button you pick them with: `ryu-hp.png`. The buttons are `lp`, `lk`, `hp`, `hk`,
   `a1` and `a2`. Plain `ryu.png` is used for every button that has no file of its own.

Names like gief, doom, bison and gouki work too. The first 16 colours are the fighter's body. If the file has more,
the next ones are the fighter's other rows, in the game's order: Cyclops's jacket, Captain America's shield. You can
add or change files while the game runs. They're read when the versus screen comes up.

In a netplay match, you and the other player see each other's colours. There's nothing to download: the game sends the
colours, never the file. F4, or F1's PALETTES (`custom_colors` in `mvc2.cfg`), chooses between everyone's colours
(`all`), only yours (`mine`), or none (`off`). With none, yours aren't sent either.

If both players would look the same, player 2 keeps the game's own colours. The character select always shows the
game's own pictures. If a file isn't used, `mvc2.log` says why.

## Saves

The Dreamcast memory card is `vmu_save_A1.bin` next to the executable, the same file Flycast uses. The arcade keeps
its settings and bookkeeping in `eeprom.bin` and `backup.bin` there.

## Linux and a Steam Machine

The Linux build is one file, `MvC2-i686.AppImage`, a 32-bit x86 program. It needs the system's 32-bit C
library, FUSE (to open the AppImage), and for the GPU renderer, a 32-bit Vulkan driver (for GL, a 32-bit OpenGL
one). SteamOS and Steam install these. Unpack the archive somewhere you can write to, like your home folder: the
game's data, `mvc2.cfg` and saves live next to the AppImage.

On a Steam Machine or Steam Deck, in Desktop Mode:

1. Unpack it (say into `~/Games/mvc2`).
2. Put the game's data in `roms/mvsc2` and `disc` there.
3. In Steam, choose Games, "Add a Non-Steam Game to My Library", Browse, and pick the `.AppImage`.

Back in Game Mode it's in your library, and the controller works like on a PC. To always start one version, put
`--arcade` or `--dc` in its Launch Options.
