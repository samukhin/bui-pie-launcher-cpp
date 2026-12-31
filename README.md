# BUI Pie Launcher (C++)

A circular application launcher and dmenu-compatible chooser for niri and other
Wayland compositors with `wlr-layer-shell`, written in C++20 on top of the C API
of [BUI](https://github.com/ppmpreetham/BUI).

The binary has no Python, BUI Python binding, or package-manager dependency. It
runs as an application launcher (pie menu), an `xdg-desktop-portal-wlr` / dmenu
chooser via `--chooser`, and a persistent command-output indicator via
`--indicator --command CMD --interval DURATION`.

![BUI Pie Launcher](docs/screenshots/launcher.png)

## Features

- Transparent fullscreen Wayland overlay on the Overlay layer with exclusive
  keyboard input (`namespace = bui-pie-launcher`).
- Native BUI pie menu with the same appearance, theme, animation, icons, and
  labels in launcher and chooser modes.
- Pie opens at the pointer position, or at screen center with `--center`.
  When full labels would extend past a screen edge, the pie shifts just enough
  to stay inside the output; launcher and chooser share this behavior.
- Categories: `Terminals`, `Development`, `Internet`, `Graphics`, `Office`,
  `Media`, `Games`, `Settings`, `System`, plus `All Apps`. Empty categories
  are hidden; above 7 categories the 6 largest remain and the rest merge into
  `Other`.
- Monochrome icon whitelist (`CONSOLE`, `FILE_SCRIPT`, `INTERNET`, `IMAGE`,
  `FILE_TEXT`, `PLAY`, `PREFERENCES`, `SYSTEM`, `SOUND`, `FILE`, `MENU_PANEL`,
  `INFO`, `LOOP_BACK`, `PLUS`).
- `More` (`PLUS`) pagination and `Back` (`LOOP_BACK`) navigation in categories,
  `All Apps`, search results, and chooser lists. At most 8 items per pie.
- Launcher search: start typing on any page to match applications, visible root
  categories, and `All Apps` case-insensitively by UTF-8 substring. Results
  show `More`/`Back` pages. Selecting a category or `All Apps` opens that page
  and clears the query; clearing the query restores the previous page.
- Pressing or dragging the pie center dead zone never selects items and never
  closes the pie. A center click toggles the branches off and back on; while
  collapsed, the compact ring/title indicator can be dragged to within 1 px of
  the output edges, and restoring branches pushes the fitted center inward so
  all items fit. Dragging moves the pie within the output bounds, with an open
  hand cursor over the center and a move cursor while dragging.
- Launcher/chooser dismiss on selection, `Escape`, focus loss, or compositor
  surface close.
- Indicator mode (`--indicator --command 'echo test' --interval 2s`) starts as a
  branchless collapsed indicator labelled with command stdout, refreshing every
  interval. Clicking the center reveals three branches: a live dark/light theme
  toggle, the launcher, and `Restart`. Selecting the launcher enters normal
  launcher navigation; `Escape` collapses the branches while the indicator
  stays alive. Keyboard shortcuts never close the indicator, and popup loss,
  focus loss, outside clicks, and `SIGUSR1` collapse it instead of terminating
  it. Refresh output is captured asynchronously, so a slow command does not
  freeze the UI or timer; expanded indicator refreshes update the title in
  place without closing or recreating the pie branches, collapse paths keep
  the timer watcher alive, and exited application children are reaped.
  `Restart` closes and re-executes the indicator with the same command,
  interval, and current theme/options. The indicator has its own instance
  lock, so it coexists with normal launcher/chooser instances.
- `--chooser` reads non-empty lines from stdin, offers the same native pie menu
  with UTF-8 case-insensitive search, keyboard/mouse navigation, paging, and
  center dragging, then prints the selected line unchanged to stdout.
  Cancellation, focus loss, or lock contention exits non-zero.
- Single-instance `flock` on `$XDG_RUNTIME_DIR/bui-pie-launcher.lock` (fallback
  `/tmp/bui-pie-launcher-<uid>.lock`); a second launcher invocation sends
  `SIGUSR1` to the running launcher and exits, toggling the open overlay
  closed without opening a second window. Indicator mode uses a separate lock
  (`bui-pie-launcher-indicator.lock`) and does not conflict with normal
  launcher/chooser runs; a second indicator exits with code 1.
- `Terminal=true` entries run inside an available terminal (`alacritty`,
  `kitty`, `foot`, `wezterm`, `xterm`, ...; override with `TERMINAL` or
  `BUI_PIE_LAUNCHER_TERMINAL`).
- Applications launch with `fork` + `setsid` + `execvp`, detached stdin/stdout/
  stderr, and inherited descriptors closed.

## Requirements

Build tools:

- `g++` with C++20, `make`, `git`, `cmake`, `ninja` (`cmake`/`ninja` may be in
  `$HOME/.local/bin`; the Makefile adds it to `PATH`).
- `curl`, `tar`, and `wayland-scanner` only when the build downloads
  `wayland-protocols` into `.deps/`.
- No Wayland development packages are needed at build time: BUI loads Wayland
  dynamically via `dlopen`.

Runtime:

- A Wayland compositor implementing `wlr-layer-shell` (for example niri, sway,
  or river).
- Wayland client libraries loaded by BUI at runtime: `libwayland-client`,
  `libwayland-cursor`, and `libxkbcommon` (plus X11 libraries only for X11).
- A font setup available to BUI/FreeType is recommended for normal labels.

BUI is cloned automatically into `.deps/BUI` at a pinned commit and built as
static libraries in `.build/bui`.

## Build and install

```bash
make                 # clone pinned BUI, build BUI and the launcher
make -j"$(nproc)"
make static          # stripped static ELF: bin/bui-pie-launcher-static
make test            # headless checks
make test-sanitize   # ASan/UBSan build + tests
make list            # ./bin/bui-pie-launcher --list
make install         # install to ~/.local/bin (override PREFIX/BINDIR)
./scripts/install.sh # thin wrapper around make install
make uninstall
make clean
make distclean       # also removes .build, .deps, and bin
make update-bui      # fetch/check out pinned BUI_REF and rebuild
```

`make` clones `https://github.com/ppmpreetham/BUI.git` into `.deps/BUI` and
checks out the pinned `BUI_REF` by default. Override `BUI_DIR`, `BUI_REPO`,
`BUI_REF`, `PREFIX`, `BINDIR`, or `VERSION` as needed. `scripts/build.sh` and
`scripts/test.sh` are thin wrappers around `make` / `make test`;
`scripts/install.sh` wraps `make install`.

`make static` builds `bin/bui-pie-launcher-static` with `-static -s`. BUI still
loads Wayland/X11 via `dlopen` at runtime, so static builds remain dependent on
the host's shared Wayland client libraries and glibc compatibility. Prefer the
dynamic build for distribution across different systems.

## Usage

```bash
./bin/bui-pie-launcher              # pie at the pointer
./bin/bui-pie-launcher --center     # pie at screen center
./bin/bui-pie-launcher --theme light
./bin/bui-pie-launcher --debug      # diagnostics on stderr
./bin/bui-pie-launcher --list       # list applications and commands
./bin/bui-pie-launcher --chooser    # stdin lines -> selected line on stdout
./bin/bui-pie-launcher --indicator --command 'echo test' --interval 2s
./bin/bui-pie-launcher --version
```

Environment variables:

- `BUI_PIE_LAUNCHER_THEME=dark|light` — default theme when `--theme` is absent.
- `TERMINAL`, `BUI_PIE_LAUNCHER_TERMINAL` — terminal override for `Terminal=true`.
- `XDG_DATA_HOME`, `XDG_DATA_DIRS`, `XDG_CURRENT_DESKTOP` — desktop entry
  discovery and filtering.
- `XDG_RUNTIME_DIR` — lock file directory.

Launcher controls: move the pointer and click a slice, or type to search. Click
the pie center to hide/show the branches, or drag the center to move the pie
within the screen; the center never selects items or closes the pie. Use
`↑`/`↓`/`←`/`→` (also `PageUp`/`PageDown`, `Home`/`End`) to select, `Enter` to
open a category/`All Apps`, activate `More`/`Back`, or launch the selected app.
`BackSpace` removes the last UTF-8 character of the query (or
goes back when the query is empty); `Ctrl+U` clears the query; `Escape` closes
the launcher.

Chooser controls: type to filter, click the pie center to hide/show the branches,
drag the pie center to move it, use
`↑`/`↓`/`←`/`→`, `PageUp`/`PageDown`, `Home`/`End`, `Enter` to accept or
activate `More`/`Back`, `BackSpace` to edit, and `Escape`/`Ctrl+C` to cancel.
The selected line is printed unchanged.

Indicator mode starts collapsed with the command's stdout on its label and
refreshes on every `--interval` (`ms`, `s`, `m`, or `h` suffix, e.g. `500ms`,
`2s`, `1m`). Timer refreshes run the command asynchronously and update the label
in place without recreating the expanded pie branches. Click the center to
reveal the theme toggle, launcher, and `Restart` branches; use
`↑`/`↓`/`←`/`→` and `Enter` to choose a branch. Selecting the launcher
opens the normal launcher pages; choosing an app launches it and returns the
indicator to its collapsed label. `Escape`/`Ctrl+C` collapse the branches but
never close the indicator, and clicking or dragging the center still moves the
collapsed indicator near the output edges.

Demo chooser (24 Monitor/Window sources, with `More` on the first page and
`More` + `Back` on later pages):

```bash
./scripts/demo.sh
```

![Chooser](docs/screenshots/chooser.png)

Example `xdg-desktop-portal-wlr` configuration:

```ini
[screencast]
chooser_type = dmenu
chooser_cmd = /home/user/bui-pie-launcher-cpp/bin/bui-pie-launcher --chooser
```

For a manual launch outside the compositor environment:

```bash
WAYLAND_DISPLAY=wayland-1 XDG_RUNTIME_DIR=/run/user/1000 \
  NIRI_SOCKET=/run/user/1000/niri.wayland-1.13099.sock \
  ./bin/bui-pie-launcher --center --debug
```

In the reference niri setup, `Mod+D` runs
`/home/user/bui-pie-launcher-cpp/bin/bui-pie-launcher`.

## Testing

```bash
./scripts/test.sh
make test
make test-sanitize
```

Headless tests cover UTF-8 helpers, CLI parsing, duration parsing, lock
exclusivity and indicator lock separation, monochrome icon whitelist,
launcher/chooser navigation, `Back`/`More`, search, paging,
pointer/keyboard/native click selection, edge fitting for long labels, launch
execution, focus handling, watcher dismissal, chooser stdin/stdout contract,
and indicator command refresh, async/non-blocking timers, in-place expanded
label updates without popup recreation, collapsed/expanded behavior, theme
toggle, launcher entry, restart argument preservation, non-dismissing keyboard
shortcuts, and application launches.

## Structure

- `src/text_util.{hpp,cpp}` — UTF-8 helpers.
- `src/pie_ui.{hpp,cpp}` — pie geometry, edge fitting, highlighting, pointer
  sync, page layout, key/host event parsing, open decision, icons, search
  title.
- `src/pie_window.{hpp,cpp}` — shared BUI window/session lifecycle for both UI
  modes, including center click collapse/expand and dragging.
- `src/pointer_compat.{hpp,cpp}` — linker-wrapped BUI pointer entrypoints that
  route center presses, clicks, and drags to the active window.
- `src/desktop.{hpp,cpp}`, `src/desktop_scan.cpp`, `src/launch.cpp` — desktop
  entry parsing, scanning, and process launch.
- `src/catalog.{hpp,cpp}` — categories, icon selection, monochrome whitelist.
- `src/ui.{hpp,cpp}` — launcher pie pages, navigation, search, launching.
- `src/chooser.{hpp,cpp}` — dmenu chooser mode.
- `src/indicator.{hpp,cpp}` — persistent command-output indicator mode.
- `src/cli.{hpp,cpp}`, `src/main.cpp` — CLI parsing, listing, entrypoint.
- `src/instance.{hpp,cpp}` — single-instance `flock`.
- `src/wayland_compat.{hpp,cpp}` — app-side Wayland scale/version compatibility
  shim and collapsed-input-region helper.
- `tests/` — split headless tests.
- `scripts/` — build, test, install, and demo helpers.
- `DOCS.md` — implementation details; `AGENTS.md` — project conventions.

## Limitations

- Requires a compositor with `wlr-layer-shell`; plain GNOME Shell/Mutter or
  unpatched KDE Plasma Wayland are not supported.
- Depends on BUI's native pie widget and Wayland layer-shell behavior.
- On HiDPI Wayland outputs the app-side compatibility shim lets BUI use the
  integer output scale and render at native resolution; `BUI_UI_SCALE` can
  adjust UI density. Fractional output scales (`1.25`, `1.5`, `1.75`) are not
  supported by BUI's native Wayland host.
- Launcher and chooser are mutually exclusive through the global single-instance
  lock; a chooser request returns exit code 1 while another instance runs and
  does not signal or close the active launcher. Indicator mode uses its own
  lock and can run alongside the launcher/chooser; only one indicator runs at a
  time.
- Wayland client libraries are loaded via `dlopen` and must be present at
  runtime.
- Desktop-entry support covers standard `Exec` field codes, localization,
  visibility filters, `Terminal=true`, and common XDG application directories;
  it is not a full desktop-environment menu implementation.
- Static builds still need compatible glibc and shared Wayland libraries at
  runtime.

## License

Licensed under the GNU General Public License, version 3 or later
(`GPL-3.0-or-later`), matching BUI's license. See [LICENSE](LICENSE).
