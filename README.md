# Omalaunch

One grid for the games installed from **Steam**, **Battle.net** and **Heroic** (Epic and GOG), newest played
first, launched with Proton. It shows up as **Games** in the Omarchy launcher
(`Super + Space`), follows the Omarchy theme and language live, and floats like
Omarchy's own apps.

## Use

Type anywhere to search, arrows to pick, Enter to play.

| Key | Action |
|---|---|
| any letter | Search (the box takes focus on its own) |
| Down, Tab | From search into the games |
| Up (first row) | To the search box |
| Down (last row) | To the bottom bar |
| Tab, Shift+Tab | Next, previous area: games, shops, settings, search |
| Arrows | Move between games |
| Enter | Play the selected game |
| Escape | Clear search, then leave it |
| F11 | Couch mode: full screen with larger cards and text |
| Ctrl+F | Go to the search line (the controller's X: the on-screen keyboard) |
| Ctrl+, | Settings |
| F5 | Rescan games |
| F1 | Show the shortcuts |
| Ctrl+Q | Quit |

Double-click also plays a game.

Couch mode starts with F11, with `omalaunch --couch` (for a menu entry or key
binding; it also switches a running copy), or always, with "Always open in couch
mode" in the settings. The settings are a panel inside the window, so they work
in couch mode too.

### Moving between the areas

The window is three areas in a loop: the search line on top, the games, and the
bottom bar. Down and Up walk the loop (search, games, bar, search); Up from the
search line wraps round to the bar. Tab and Shift+Tab walk it from anywhere, in the
order games, shops, settings, search: the shops and the settings are two stops of
their own, though Left and Right also walk across both.
Leaving the games for the bar remembers the column, so Up from the bar lands on
the same card in the last row. In the bar, Left and Right pick a shop or the
settings and Enter opens it. The area that has the keys is marked like the search
line is: a thin accent border (and the card highlight dims while it is elsewhere).

### The bottom bar and the settings

On the left of the bottom bar are small icons of the shops installed on this
machine: Steam when its program is found, Battle.net when its client is set up.
Click one to open that shop's own app without a game; Omalaunch then quits, as it
does for a game. A running Steam gets its window shown and a second one is never
started; a running Battle.net is brought forward, and the one you open is yours:
Omalaunch never stops it. The icons are single-color glyphs from the Nerd Font
(JetBrainsMono Nerd Font, which Omarchy installs), so they take the theme's colors
like Omarchy's own icons. On a machine whose fonts lack them, the icon theme's
picture is used instead, and then the shop's first letter, so a button is never
blank.

On the right is the settings button (Omarchy's own settings glyph, or Ctrl+,). It
opens a window of its own with the Battle.net client and prefix, how long to
keep Battle.net running after a game (a row of choices that Left and Right pick), and whether to download missing covers.
Each change is saved at once into `games.toml`, only that line: your comments and
games stay as they are, and the first save leaves a copy as `games.toml.bak`.
Esc closes the settings window and nothing else. It is all keyboard: Tab or
Up and Down move between the controls (each shows the same accent border when it
has the keys), Left and Right change the choice row and the covers switch, Space
or Enter toggles and presses, and Esc closes.

After a game starts, the window gets out of the way: with a Steam game the app
quits; with a Battle.net game it hides, stays alive to watch the game, then
stops Battle.net and quits when you quit the game. A second start of Omalaunch
just brings the running window back.

## Controller

A game controller works in the window: the D-pad or left stick moves, **A** plays,
**B** goes back and then quits, **LB/RB** jump between areas, **X** opens an
on-screen keyboard for the search, **Y** shows help, **Start** opens the settings
and **Back + Start** switches couch mode. The hints on screen show pictures of the
buttons, in Xbox or PlayStation style by the controller last used. Controllers
that SDL knows work in whatever mode they are in; `omalaunch --controllers`
shows what one sends.

**Holding Back for half a second** opens Omalaunch from anywhere. A small
background program, started by udev only while a controller is connected, listens
for it (it is ignored while a game is in front). `omalaunch --couch` opens in
couch mode: full screen with larger cards, also on **F11**. Both are set in the
settings, including whether a controller opens couch mode.

## Keyboard shortcut

The first time the window opens on Hyprland, Omalaunch asks once whether to add
**Super + Alt + P** to open it. Saying yes adds one marked block to the end of
`~/.config/hypr/bindings.lua` (after copying the file to `bindings.lua.bak.<time>`);
a change Hyprland does not accept is undone. If that key is taken, the next free
one is used. The settings can add or remove it later. Nothing is added without
asking, and nothing is added when a binding for `omalaunch` is already there.

## Install

For Omarchy. Get the source (the repository's Code button shows its
address), then in its folder:

```sh
sudo pacman -S --needed base-devel git   # what makepkg needs
bin/install     # builds, tests and packages with makepkg, then installs (asks for sudo)
```

Needs `qt6-base qt6-declarative qt6-wayland qt6-imageformats` (the package pulls
them in). No shop is required: use Steam, Heroic, Battle.net or any mix of them.
`hyprland` is optional: it hides Battle.net while a game runs.

To update later: `git pull`, then `bin/install` again.


## Setting up shops

When no installed games are found, a setup panel shows each shop and its state. It
is also behind **Set up shops** in the settings. For Steam and Heroic, **Install**
opens a terminal running Omarchy's own installer (`omarchy-install-gaming-steam` or
`-heroic`), which picks the graphics drivers and asks for your password there. The
panel looks again when you come back to it, or on F5.

**Battle.net** is found by itself, with its installed games. **Install** runs
Omarchy's installer (`omarchy-install-gaming-battlenet`, which uses umu-launcher and
GE-Proton). A new Battle.net may start in the Americas region: set it to yours, or
games you already have may not be found.

Omalaunch looks in `~/Games/battlenet`, other folders in `~/Games`, Steam's
`compatdata` (a Battle.net added to Steam as a non-Steam game, which needs Proton
Experimental and the Steam Linux Runtime), and at a running Battle.net, which it then
remembers. The client and the games may be in any folder or drive: Battle.net's own
records say where. Setups made with plain Wine, without Proton, are not picked up. To
choose one yourself, name it in `games.toml` (below); a path there that no longer
exists is ignored. Omarchy's Battle.net
in `~/Games/battlenet` comes before one inside Steam, even one named there.

Steam is found through `~/.steam`, so a moved data folder works, as do games in any
Steam library and the Flatpak version. Heroic is found on `PATH`, through its app
menu entry (an AppImage in any folder) or as a Flatpak; its games may be anywhere.

## Epic and GOG games through Heroic

Epic and GOG games installed in the [Heroic Games Launcher](https://heroicgameslauncher.com/)
show up on their own; there is nothing to set up. Omalaunch reads Heroic's list of
installed games and asks Heroic to start the one you pick, so Proton, the game's
settings and your sign-in stay in Heroic. After Enter the window goes away; when the
game's program (or any program from the game's folder) appears, Omalaunch quits. If
none has appeared after 3 minutes, the window comes back with a message and Heroic's
window is opened, since it may be waiting for you. A Heroic button in the bottom bar opens Heroic itself.

Tested with Heroic 2.22.4 from the Arch package, with one game on one computer. The Flatpak version is looked for
too, but has not been tested. Amazon and sideloaded games are not listed. To
leave Heroic out, switch it off in the settings, or in `games.toml`:

```toml
[heroic]
enabled = false
```

## Setting up Battle.net

Steam games are found on their own, from every library Steam knows about. Battle.net
games it knows are listed on their own too; for anything else, copy
`examples/games.toml` to `~/.config/omalaunch/games.toml` and edit it:

```toml
[battlenet]                 # only for a Battle.net that is not found by itself
exe    = "/path/to/Battle.net.exe"
prefix = "/path/to/its/prefix"      # the folder that holds pfx/

[[game]]
name    = "World of Warcraft"
product = "WoWF"      # what Battle.net is asked to launch
process = "Wow.exe"   # watched to know when the game has quit
```

`~` means your home folder, so the file can move between machines.

### How a Battle.net game is launched

Battle.net only gives a game a valid login when Battle.net itself starts the
game, so Omalaunch never runs `Wow.exe` directly:

1. start Battle.net in its Proton prefix, inside the Steam Linux Runtime
   (Proton run straight from a terminal gives a black window),
2. wait for `Logged into Battle.net successfully` in its log,
3. send it `Battle.net.exe --exec="launch <product>"`,
   - if Battle.net has to update the game first (it logs `Update started`), its
     window is brought into view so the update can be watched (the launch pill
     goes away, since the window shows the progress); when the update is done (`Update completed`)
     the launch request is sent again, because Battle.net drops the first one,
4. when the game's process is gone, stop that prefix's wineserver, but only if
   Omalaunch started Battle.net.

If something goes wrong (Battle.net needs a login, the game never starts) the
window comes back with the reason and Battle.net's own window is moved into
view. A killed app is cleaned up on the next start from
`~/.local/state/omalaunch/session.json`.

### Keeping Battle.net ready

Starting Battle.net takes 6 to 10 seconds, most of the wait for a game. With
`keep_running = 10` under `[battlenet]` in `games.toml` (minutes, up to 240; also
in the settings window), a
Battle.net that Omalaunch started stays running, logged in and hidden, for that
long after the game closes. The next Battle.net game then starts at once.
Omalaunch waits in the background without a window, stops Battle.net when the
time is up and then quits; Esc or closing the window only hides it. Starting a
Steam game, or quitting with Ctrl+Q, stops the kept Battle.net straight away.
The default is `0`: Battle.net stops with the game. It uses memory while it is
kept, so it is off unless you ask for it.

## The icon follows the theme

The launcher draws an icon file as it is, and Omarchy has no recoloring for app
icons, so Omalaunch keeps its own icon in step with the theme: a plain gamepad in
the color the menu draws its own icons in, the theme's foreground. On every start it writes the
themed icon to `~/.local/share/icons/hicolor/scalable/apps/omalaunch.svg`, which
the launcher reads before the system one, and installs a `theme-set` hook
(`~/.config/omarchy/hooks/theme-set.d/50-omalaunch-icon`, via
`omarchy hook install`) that runs `omalaunch --refresh-icon` after each theme
change. The package's own icon, colored when it was built, is the fallback.

Run `omalaunch --refresh-icon` once after installing to set both up without
opening the window. To remove them after uninstalling the package, delete those
two files.

## Moving to another machine

Install the package, copy `~/.config/omalaunch/games.toml`, and fix the paths in
it. Games, Proton prefixes and Battle.net logins stay on each machine.

## Files

| Path | What |
|---|---|
| `~/.config/omalaunch/games.toml` | Battle.net setup and games |
| `~/.local/state/omalaunch/last-played.json` | When each game was last launched from here |
| `~/.local/state/omalaunch/session.json` | Only while a Battle.net game is being watched |
| `~/.local/share/icons/hicolor/scalable/apps/omalaunch.svg` | The icon, in the theme's colors |
| `~/.config/omarchy/hooks/theme-set.d/50-omalaunch-icon` | Recolors the icon on a theme change |

## Develop

```sh
bin/build   # build/omalaunch
bin/test    # unit tests, offscreen
```

Theme, translator and build scripts follow Omacut and Monologue
(MIT, David Heinemeier Hansson).

## Steam is never started twice

If a Steam client is already running, a game is handed to it with `steam -ifrunning`,
which never starts a client of its own. Steam is only started when none is running.
Two clients at once break Proton games (their helper service fights over one name), so
the log warns when it finds more than one.

## Cover art

Each game gets the first cover that exists:

1. `cover = "/path/to/image"` in `games.toml`.
2. Art already on the disk: Steam's library cache for Steam games, and Blizzard's
   official key art from the Battle.net client's cache for Battle.net games.
3. A download from Steam's public image server, for games that have a Steam page.
   Games not from Steam are looked up in Steam's store by their exact name.
   Covers are kept in `~/.cache/omalaunch/covers`. A game nothing finds is not asked
   about again for a week. No account or key is needed.
4. The first letter of the game's name.

Only the game's name or Steam id is sent, to Steam; for a Heroic game without a
saved picture, its cover is downloaded from the address Heroic has for it (Epic's
or GOG's image server). To keep the app fully offline,
add this to `games.toml` (or start it with `OMALAUNCH_OFFLINE=1`):

```toml
[covers]
online = false
```

## Log

Everything the app does is written to `~/.local/state/omalaunch/omalaunch.log`
(rotated at 5 MB; the older half is `omalaunch.log.1`). Each line is a timestamp, a
level, an area and a message:

```
2026-11-09T03:28:53.830 INFO  perf      first frame shown 85 ms after start
```

Areas: `app` (starts, searches, launches, window), `scan` (Steam and `games.toml`),
`battlenet` (every step of a Battle.net launch), `covers`, `hypr`, `theme`, `perf`.
`perf` lines time the work that runs on the window's thread; anything slow is a
`WARN`, and `ui thread stalled` means the window froze for that long. Memory use
is sampled every minute. Watch it live with `tail -f ~/.local/state/omalaunch/omalaunch.log`.

## Light on resources

- The window is drawn in software, with no GPU driver and no GTK loaded, which keeps
  the app at about 90 MB resident (48 MB of it private) instead of 166 MB. Set
  `QSG_RHI_BACKEND=opengl` to use the GPU instead.
- While a Battle.net game runs the window is destroyed, and made again when the game
  ends or a second start asks for it.
- Nothing polls: Hyprland's corner rounding is read only while the window is visible,
  and "is the game still running" scans `/proc` instead of starting `pgrep`.
- Battle.net's windows are kept out of sight by a temporary Hyprland window rule that
  the app switches on for the session and off again afterwards, so they never flash
  on screen. Hyprland older than 0.55 falls back to moving them after they open.

## Launch feedback

When a Battle.net game starts the window goes away, so the small "launching" pill at the
bottom of the screen, the one Omarchy's launcher shows for slow apps, says what is
happening: "Starting Battle.net…", then "Launching the game…" in place, and it closes
when the game is up. A problem is shown as a notification that stays until dismissed,
because the pill cannot stay up to be read. Steam games get a short "Starting…" pill.
Without Omarchy's shell, plain notifications are used instead, and without
`notify-send` nothing is shown and everything else works.
