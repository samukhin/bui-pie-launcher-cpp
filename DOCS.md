# DOCS.md

Implementation details for the `bui-pie-launcher` C++ launcher.

## Overview

- Language: C++20, without Python or BUI Python bindings.
- UI and input: BUI C API (`BK_*`), static libraries `libbui_kit.a`,
  `libbui_gpu.a`, `libbui_core.a`.
- Window: Wayland layer-shell surface on the Overlay layer (`namespace =
  bui-pie-launcher`, exclusive keyboard).
- Project directory: `/home/user/bui-pie-launcher-cpp`.
- External BUI sources by default: `.deps/BUI` (git clone).
- BUI build: `.build/bui`; launcher objects: `.build/obj`.

## File structure

- `src/text_util.{hpp,cpp}` — shared UTF-8 helpers: code point iteration,
  control character removal, truncation, `lowercase_utf8`, printable text
  checks.
- `src/pie_ui.{hpp,cpp}` — shared pie-mode primitives: timer/page-size
  constants, `BK_EV_KEY` and key-to-action parsing, pie geometry, selected
  slot highlighting, pointer synchronization, `shown/next_offset/overflow`
  page slicing, open-position selection, boundary-safe center fitting,
  monochrome icons, and search titles.
- `src/desktop.{hpp,cpp}` — `.desktop` parsing, `Exec`, field codes,
  `read_desktop_entry`.
- `src/desktop_scan.cpp` — XDG directories, `.desktop` traversal, command
  availability checks, `load_applications`.
- `src/launch.cpp` — environment handling, `split_shell_words`/`shell_join`,
  terminal selection, `build_launch_argv`, `launch_app`.
- `src/desktop_internal.hpp` — internal shared declarations (`trim`, PATH
  executable lookup).
- `src/catalog.{hpp,cpp}` — categories, root category selection, monochrome
  icon selection.
- `src/pie_window.{hpp,cpp}` — shared BUI window lifecycle for the launcher
  and chooser: custom root/context/window creation, callbacks, layer-shell,
  timers, `attempt/open`, popup watcher, closing, cleanup, center click
  collapse/expand, collapsed ring/title drawing, and center dragging.
- `src/pointer_compat.{hpp,cpp}` — registry from `BKContext` to `PieWindow`
  plus linker-wrapped `BK_press`/`BK_release`/`BK_motion`/`BK_cancel` entry
  points. Presses in the `12 * scale` pie center dead zone are consumed by
  `PieWindow::handle_pointer_press()`. Releasing without exceeding the
  `4 * scale` drag threshold toggles the collapsed state. BUI's native pie
  `pie_arrange()` clamps its center to a hard-coded margin (`radius + 6 * unit`
  horizontally, `radius + 2.5 * unit` vertically) that is much larger than the
  collapsed ring needs, so collapsed mode closes the pie popup and keeps only
  the custom root node active: `pie_fit_collapsed_center()` fits the ring and
  title to a `1 * scale` edge pad, and `pie_draw_collapsed()` draws the
  theme-matched ring, pointer-sector highlight, outline, and title directly in
  the root custom node's draw callback. Pressing outside the collapsed ring
  dismisses the overlay. The next center click restores the branches with
  `BK_open_pie()` and refits using `pie_fit_center()` over the actual items and
  title, pushing the center inward as needed so every branch stays inside the
  output. Motions past the threshold set the drag flag, move the stored anchor
  (clamped to the output), and rerender at the new fitted center without
  toggling on release. Center gestures suppress item selection and synthetic
  highlights; cursor override shows a hand over the center and
  `BK_CURSOR_MOVE` while dragging. Pointer and highlight helpers treat
  `menu_x_`/`menu_y_` as the already-fitted actual center, so collapsed
  coordinates outside BUI's native margins remain clickable and draggable. The
  wrapper calls the real `BK_motion()` for pointer/cursor/hover updates and
  disables animations only while rerendering during a drag, restoring
  `bk_animations_enabled()`.
- `src/wayland_compat.{hpp,cpp}` — app-side Wayland compatibility shim:
  `wayland_clamp_global_version()` clamps the `wl_compositor` global version
  advertised to BUI at 5, and `__wrap_wayland_dynload_client_init` intercepts
  the first `wl_proxy_add_listener` call (BUI's `wl_registry_add_listener`) to
  rewrite the registry global callback and capture an extra `wl_compositor`
  binding. This makes BUI use its output-scale fallback instead of waiting for
  `preferred_buffer_scale`. `wayland_set_window_input_region()` creates a
  `wl_region`, adds the requested rectangle, applies it to the layer surface,
  and destroys the region; the indicator uses it to limit pointer input to the
  collapsed ring/title and to avoid covering the output before its first
  layout. Shim installation is guarded against repeated initialization. BUI
  sources are not modified; the shim depends on BUI's internal
  `wayland_dynload_client` table and must be rechecked when updating `BUI_REF`.
- `src/ui.{hpp,cpp}` — launcher pie menu, pages and `Back`, application and
  category search, application selection; shared protected navigation hooks
  used by indicator mode.
- `src/chooser.{hpp,cpp}` — dmenu chooser for `xdg-desktop-portal-wlr` using
  the native BUI pie menu.
- `src/indicator.{hpp,cpp}` — persistent indicator pie: command capture and
  formatting, interval refresh, collapsed/expanded indicator root with theme
  toggle, launcher, and restart branches, non-dismissing key handling,
  on-demand keyboard interactivity, and input-region updates.
- `src/cli.{hpp,cpp}` — CLI parsing, help, `--version`, duration parsing, theme
  and mode validation.
- `src/instance.{hpp,cpp}` — single-instance locking via `flock` for the
  launcher/chooser and the separate indicator lock.
- `src/main.cpp` — `--list`, chooser stdin reading, indicator dispatch, launch,
  and result output.
- `Makefile` — BUI clone/build, launcher build, tests, static build.
- `scripts/build-bui.sh` — clone pinned BUI and build static libraries.
- `scripts/build.sh`, `scripts/test.sh`, `scripts/install.sh` — wrappers
  around `make` / `make test` / `make install`.
- `scripts/demo.sh` — demo chooser run over a list of 24 Monitor/Window
  sources with `More` and `Back` buttons.
- `tests/` — split headless tests (`test_core.cpp` including `test_text_util`
  and `test_core`, `test_launcher.cpp`, `test_chooser.cpp`, `test_cli.cpp`,
  `test_boundaries.cpp`, `test_main.cpp`) and shared `test_support.hpp`.
- `LICENSE` — GPL-3.0-or-later; `README.md` — user documentation;
  `docs/screenshots/` — screenshots.

## CLI

- `--list` — print discovered applications, categories, commands, and icons,
  then exit. Does not take the single-instance lock.
- `--chooser` — read non-empty lines from stdin, show the circular BUI pie
  menu with search, and print the selected line to stdout. Requires the
  single-instance lock; cancellation or a busy lock exits with a non-zero
  status.
- `--indicator` — run a persistent indicator overlay. Requires `--command`;
  incompatible with `--chooser`. Uses its own lock path.
- `--command CMD` — shell command whose stdout labels the indicator. Output is
  captured with `fork` + `setsid` + `/bin/sh -c`, read through a pipe, and
  killed after a 2 s timeout; empty/failed output clears the label. Captured
  text has whitespace collapsed and control bytes stripped, and is truncated
  for display with the shared UTF-8 helper.
- `--interval DURATION` — indicator refresh interval (default `2s`). Parsed by
  `parse_duration_ms()` with `ms`, `s`, `m`, or `h` suffix; zero, negative, or
  invalid values are rejected.
- `--center` — use the center of the screen as the opening anchor instead of
  the pointer position; boundary fitting can still shift it if full labels
  would overflow.
- `--theme dark|light` — BUI theme (default: `dark`). Light mode overrides
  BUI's dark `pie_menu` preset colors with light branch backgrounds, hover
  fills, borders, and dark text so the pie matches the light chrome.
- `--debug` — diagnostics on stderr.
- `--version` — version.
- `-h`, `--help` — help.

Environment variables:

- `BUI_PIE_LAUNCHER_THEME` — default theme when `--theme` is not passed.
- `TERMINAL` — terminal command for `Terminal=true`.
- `BUI_PIE_LAUNCHER_TERMINAL` — higher-priority terminal override.
- `XDG_DATA_HOME`, `XDG_DATA_DIRS`, `XDG_CURRENT_DESKTOP` — `.desktop`
  discovery and filtering.
- `XDG_RUNTIME_DIR` — lock file location.
- `PieWindow::run_window()` sets `BUI_APP_ID=bui-pie-launcher` and
  `BUI_WINDOW_BACKEND=wayland` if they are not already set.

## Application discovery and loading (`desktop.cpp`, `desktop_scan.cpp`, `launch.cpp`)

- Directories: `$XDG_DATA_HOME/applications` (or
  `~/.local/share/applications`), `$XDG_DATA_DIRS/applications` (default
  `/usr/local/share:/usr/share`), plus Flatpak exports.
- `.desktop` files are scanned recursively; `desktop_id` is derived from the
  relative path with `/` replaced by `-`.
- Duplicate `desktop_id` entries are discarded in favor of the first file
  found.
- Handles `Type=Application`, `Hidden`, `NoDisplay`, `OnlyShowIn`,
  `NotShowIn`, `TryExec`/executable availability, localized strings, `Name`,
  `Comment`, `Icon`, `Categories`, `Terminal`, and `Path`.
- `Exec` parsing supports quotes/escaping and field codes (`%f`, `%F`, `%u`,
  `%U`, etc.; non-argument codes are removed).
- Application sort order: lowercase UTF-8 `name`, then `desktop_id`.
- `Terminal=true` entries are wrapped in an available terminal (`alacritty`,
  `kitty`, `foot`, `wezterm`, `xterm`, ...; `BUI_PIE_LAUNCHER_TERMINAL` and
  `TERMINAL` are honored).

## Application launching

- `build_launch_argv()` and `launch_app()` live in `launch.cpp` together with
  terminal selection and shell parsing.
- `launch_app()` calls `fork()`.
- In the child: `setsid()`, redirect stdin/stdout/stderr to `/dev/null`, close
  all fds `>= 3` (including the lock fd and Wayland connection), `chdir(cwd)`
  when needed, and `execvp()`.
- The parent does not wait for the child; `fork` errors propagate as
  exceptions.
- After an application is selected, the launcher sets `pending_close` and a
  `0` timer so BUI can close the popup/window cleanly.

## Categories and icons (`catalog.cpp`)

- Categories: `Terminals`, `Development`, `Internet`, `Graphics`, `Office`,
  `Media`, `Games`, `Settings`, `System`, `Other`, plus `All Apps` at the
  root.
- Empty categories are hidden.
- When there are more than 7 categories, `select_root_categories()` keeps the
  6 largest and merges the rest into `Other`; the final root with `All Apps`
  fits within 8 pie items.
- Each category has a key and icon; `app_icon_for()` additionally considers
  `TerminalEmulator`, `TextEditor`, `Audio`, `Mixer`, and names such as
  `htop`, `pavucontrol`, `vim`.
- All icons pass through `mono_icon()`/`MONO_ICONS`; allowed names are
  `CONSOLE`, `FILE_SCRIPT`, `INTERNET`, `IMAGE`, `FILE_TEXT`, `PLAY`,
  `PREFERENCES`, `SYSTEM`, `SOUND`, `FILE`, `MENU_PANEL`, `INFO`, `LOOP_BACK`,
  `PLUS`. Everything else falls back to `FILE`.

## Window and lifecycle (`pie_window.cpp`)

- `PieWindow` encapsulates the shared window, callbacks, and lifecycle;
  `Launcher` and `Chooser` derive from it and implement `on_menu_open`,
  `handle_key`, `sync_pointer_selection`, and `dismiss`.
- Creation order:
  1. `pie_apply_theme(theme)`: `BK_set_theme(theme)`, then the light pie
     palette override for `light`.
  2. Root `custom` node with `events=1`, `BK_custom_set()` callbacks, and
     `custom_draw_cb()` drawing the collapsed ring/title while collapsed.
  3. `BK_context_new(root)`, host `BKHost.emit` installed before window
     creation.
  4. `BK_window_new(ctx, "Applications", 640, 480)`.
  5. Install `on_timer`, `on_close`, `on_frame`, `on_focus` callbacks.
  6. Check `BK_window_wm_get(win, "layer", ...)` — fail if layer-shell is
     unavailable.
  7. `BK_window_wm(win, "transparent", 1)`,
     `BK_window_wm(win, "anchor", 15)`,
     `BK_window_wm(win, "layer", 3, layer_keyboard_interactivity())`,
     `BK_window_show(win)` and the `on_window_ready()` hook.
  8. `20ms` timer, then `BK_window_run()`.
- `BK_window_wm("layer", 3, 1)`: Overlay layer, exclusive keyboard for the
  launcher and chooser. Indicator mode overrides
  `layer_keyboard_interactivity()` to `2` (on-demand), so the persistent
  indicator does not hold an exclusive keyboard grab while collapsed; clicking
  the indicator gives it focus for navigation, and its root host callback
  consumes keys so native popup shortcuts cannot close it. Indicator's
  `on_window_ready()` sets an empty input region until the first indicator
  render limits input to the collapsed ring/title.
- `BK_window_wm("anchor", 15)`: anchors on all four edges, size 0×0 — the
  surface stretches across the whole output, exclusive zone 0.
- Pointer and size: `BK_window_get_size()` and
  `BK_window_wm_get(win, "pointer", ...)`. Wait up to 1 s for a usable size
  and up to 0.18 s for pointer coordinates; size fallback is 1280×800. With
  `--center` or without pointer coordinates, the opening anchor is the screen
  center; otherwise it is the pointer position. The anchor is stored as
  `anchor_x_`/`anchor_y_`, and each page is fitted inside the output before
  `BK_open_pie()`.
- `BK_EV_KEY` arrives at the root node with `events=1` before the pie menu as
  `"text\tkeysym"`. `host_emit` parses it, calls `handle_key()`, and marks the
  event handled through `BK_key_taken()` so native `pie_key()` does not
  intercept search input or trigger old letter accelerators. `Escape`/`Esc`
  and `Ctrl+C` close the whole launcher.
- Before handling, `BK_key_release(ctx, keysym, mods)` resets
  `ctx->key_held`: a pie reopened while a key is held must not treat that key
  as the opening key and select an item on release.
- `on_frame` reads the real pointer position through
  `BK_window_wm_get(win, "pointer", ...)` and synchronizes `selected_row_`
  with the pointer direction outside the `12 * scale` dead zone. Synthetic
  `BK_motion()` used for highlighting does not change the real pointer, so
  keyboard selection is not overwritten.
- `on_focus(active=1)` records that focus was acquired; a later
  `on_focus(active=0)` closes the launcher (initial focus-out before focus-in
  is ignored).
- The `50ms` timer (`watch_popups`) watches `BK_popup_count(ctx)` while the
  pie is expanded: when the menu closes (selection, `Escape`, `SIGUSR1`,
  focus loss, compositor close), it closes the overlay. Collapsed mode has no
  popup by design, so the watcher keeps the overlay alive while collapsed. A
  center dead-zone press does not close the popup.
- `run_window()` installs a `SIGUSR1` handler through `sigaction()` with
  `SA_RESTART`; the async-signal-safe handler only sets a file-scope
  `volatile std::sig_atomic_t` flag. The previous `sigaction` is restored and
  the flag cleared in `cleanup()`.
- `on_timer_cb()`, `on_frame_cb()`, and `watch_popups()` check that flag; when
  set, they clear it, log `received SIGUSR1; dismissing` in debug mode, and
  call `dismiss()`. This closes the open launcher (or cancels the chooser)
  when another launcher invocation signals the lock owner. Dismiss paths that
  leave the window alive, such as indicator collapse and popup watcher loss,
  always reschedule the `50ms` timer so the event loop does not lose its timer
  chain and sleep forever with no timeout.
- `on_close` from the compositor sets `closing/closed` and ends the loop.
- After `BK_window_run()`: release `win`, `ctx`, `root`.

## Pie pages, Back, and More

- `open_menu()` stores anchor coordinates/size, clears the navigation stack
  and search, and pushes the root page.
- `render_page()` builds items for the current page, computes the actual
  center with shared `pie_fit_center(anchor_x_, anchor_y_, menu_w_, menu_h_,
  specs, title)`, updates `menu_x_`/`menu_y_`, and calls
  `BK_open_pie(ctx, specs, n, title, menu_x_, menu_y_)`. When the search query
  is non-empty, the search result page is rendered; otherwise `Root`,
  `Category`, or `AllApps`. Every pie menu has at most 8 items
  (`kMaxPieItems`).
- Boundary fitting uses the same geometry as BUI: radius `100 * scale`,
  item height `1.5 * unit`, BUI text padding/icon width, and the native base
  margins (`radius + 6 * unit` horizontally, `radius + 2.5 * unit`
  vertically). `pie_fit_center()` measures the current labels and title,
  clamps the anchor only when an outer item or the title would leave the
  output, and falls back to the closest BUI-allowed center if the content is
  larger than the output. The fitted center is recalculated on every page,
  search, and paging redraw, and is used consistently for `BK_open_pie()`,
  `pie_highlight_slot()`, and `pie_pointer_slot()` so keyboard highlighting,
  pointer direction selection, and native clicks agree with the drawn pie.
  Launcher and chooser both call this shared helper; the pointer is not locked
  to the fitted center.
- Root: up to 7 categories + `All Apps` (`MENU_PANEL` icon). If there are no
  applications, a single disabled `No applications found` item with an
  `INFO` icon is shown.
- Category/`All Apps` page: application list; when overflowing, the first 6
  applications, `More` (`PLUS`, advances offset), and `Back` (`LOOP_BACK`).
  When not overflowing, all remaining applications + `Back`.
- `Back` exists on every page except the root; navigation is implemented
  through `fn`/`data` (`PickKind::Category`, `AllApps`, `More`, `Back`, `App`,
  `SearchMore`, `SearchBack`, `None`) rather than nested BUI `.sub` menus so
  `Back` and `More` work at every level.
- `PickData` and application rows live in `Launcher`: `pick_data_` is a
  `deque` for stable `BKMenuSpec.data` pointers, and `row_actions_` keeps
  copies of current items for keyboard activation. `BKMenuSpec` is copied
  inside `BK_open_pie`; `on_item_pick()` copies `PickData` before any
  possible redraw.
- After the application selection `fn` runs, BUI has already closed the
  popup; `pick_app()` launches the process and calls the virtual
  `finish_app_pick()`. The normal launcher sets `pending_close=true` and
  schedules a `0` timer that closes the window; the indicator overrides
  `finish_app_pick()` to collapse and stay alive.

## Launcher search

- `all_apps_` is sorted by lowercase UTF-8 `name`. The constructor builds
  `search_targets_`: first root categories (`PickKind::Category` with an index
  into `root_categories_`), then all applications (`PickKind::App` with an
  index into `all_apps_`), and finally `All Apps` (`PickKind::AllApps`). Each
  entry stores `lowercase_utf8()` of its name up front.
- Typing any printable text (without `Ctrl`/`Alt`) appends it to `query_`;
  search matches a substring in the names of all applications, visible root
  categories, and `All Apps` regardless of the current page. `All Apps` is
  last so a query like `app` shows applications first. An empty query renders
  the normal `nav_stack_` page, which is preserved during search.
- `apply_search_filter()` fills `search_matches_` with indices into
  `search_targets_`, resets `search_top_`, `search_history_`, and
  `selected_row_` to 0. `search_top_` is the offset into `search_matches_` for
  the current search page.
- Category results use the category icon, application results use
  `app_icon_for()`, and `All Apps` uses `MENU_PANEL`. Selecting a category or
  `All Apps` from search calls `reset_search()` and opens the corresponding
  page, so the query does not remain active.
- Search title: `Search: <query>` (control characters stripped, query limited
  to 32 UTF-8 code points, and `(N+)` appended on pages after the first). If
  there are no matches, a disabled `Nothing found` item with an `INFO` icon
  is shown; `Enter` on it is ignored.
- Search pages use the shared `pie_page_slice()`: when overflowing, the first
  page shows 7 results and `More`; subsequent pages show 6 results, `More`,
  and `Back`. `SearchMore` saves `search_top_` in `search_history_`;
  `SearchBack` restores it. Changing or clearing the query resets search page
  history.
- `BackSpace` removes the last UTF-8 code point of the query; if the query
  becomes empty, the saved `nav_stack_` page is restored. If the query is
  already empty, `BackSpace` calls `go_back()` and returns from a
  category/`All Apps` page to the root. `Ctrl+U` clears the query and returns
  to the original page.
- `↑`/`←` and `↓`/`→` move `selected_row_` across visible items (including
  `More`/`Back`); `PageUp`/`PageDown` move by 8 items; `Home`/`End` jump to
  the edges; `Enter` activates the selected item. Highlighting uses
  `highlight_selected()` and `BK_motion()` toward the slot direction, as in
  the chooser. Keyboard selection and native mouse clicks converge through
  `activate_pick()` and `PickKind`.

## Chooser mode (`--chooser`)

- `main.cpp` reads stdin until EOF, ignores empty lines, preserves all other
  lines unchanged, and passes them to `Chooser`. If stdin cannot be read, the
  process exits with code 1.
- The chooser takes the same `InstanceLock` as the launcher. If the lock is
  already held, the chooser exits immediately with code 1 without creating a
  window.
- The chooser uses the shared `PieWindow` lifecycle like the launcher:
  `BUI_APP_ID=bui-pie-launcher`, `BUI_WINDOW_BACKEND=wayland`, theme from
  `--theme`, transparent Overlay layer shell with exclusive keyboard,
  `BK_window_new(ctx, "Select source", 640, 480)`, size/pointer waits,
  `--center`, `20 ms` open timer, `50 ms` popup watcher, cancellation on focus
  loss, and `on_close`.
- Every chooser redraw uses the same shared `pie_fit_center()` boundary
  fitting as the launcher. Long source labels near a screen edge shift the pie
  just enough to stay inside the output; transitioning to another page or
  search result recalculates the center for the new labels.
- Visually, the expanded chooser uses native `BK_open_pie()` with the same
  radius, ring thickness, theme colors, shadows, animation, font, icons, and
  labels as the launcher. The collapsed ring and title are drawn by the shared
  `pie_draw_collapsed()` custom-node renderer with matching theme colors and
  geometry, so the chooser looks the same as the launcher in both modes.
- Pie title is `Search` or `Search: <query>` (control characters stripped,
  title limited to 32 UTF-8 code points). Row labels are limited to 52 code
  points only for display; filtering and the returned value always use the
  original line.
- A pie shows at most 8 items. `rows_` stores visible actions
  (`RowKind::Source`, `More`, `Back`), `filtered_` stores indices of matching
  original lines, and `selected_row_` stores the selected visible item. On the
  first page when overflowing, 7 lines and `More` (`PLUS`) are shown. On later
  pages when overflowing, 6 lines, `More`, and `Back` (`LOOP_BACK`) are shown;
  when not overflowing, the remaining lines and `Back`. `More` saves the
  current `top_` in `page_history_` and opens the next page; `Back` restores
  `top_` from history. With no lines, a disabled `No sources` item with an
  `INFO` icon is shown; if filtering matches nothing, `Nothing found`.
- Search: `lowercase_utf8()` is applied to source lines and the query, then a
  substring match is checked (`std::string::find`). An empty query matches all
  lines. Changing the query resets `selected_row_` and `top_` to 0 and clears
  `page_history_`.
- Keys arrive at the root node with `events=1` before the pie menu because
  `BK_EV_KEY` is delivered as `"text\tkeysym"` through `BKHost.emit`.
  `Chooser::host_emit_cb()` parses it with shared `parse_host_key_event()`,
  calls `handle_key()`, and always marks the event handled via
  `BK_key_taken()` so native `pie_key()` does not intercept search input.
- Before handling, `BK_key_release(ctx, keysym, mods)` is called: this resets
  `ctx->key_held` so a `BK_open_pie()` reopened while handling a keypress does
  not remember the current key as the pie opening key and try to pick an item
  on release.
- Key map: printable `text` appends to the query; `BackSpace` removes the last
  UTF-8 code point; `Ctrl+U` clears the query; `↑`/`←` and `↓`/`→` move
  selection over visible items clamped at the edges; `PageUp`/`PageDown` move
  by 8 items; `Home`/`End` jump to the start/end of visible items;
  `Enter`/`KP_Enter` activates the selected item (`Source` returns the line,
  `More` opens the next page, `Back` returns to the previous page); `Escape`,
  `Ctrl+C`, and popup close cancel the chooser. `Enter` on an empty result does
  nothing. Other keys with `Ctrl`/`Alt` are ignored. Clicking the pie center
  dead zone toggles the chooser branches without selecting a row; dragging the
  center leaves the chooser open, moves the pie within the output bounds, and
  does not toggle the branches.
- Selection highlight: BUI pie stores the active item in its internal `n->hot`,
  updated only from pointer movement in `pie_move()`. The public API does not
  allow writing `hot` directly, so `highlight_selected()` calls `BK_motion()`
  to a point at radius `70 * scale` in the slot direction. Native `pie_move()`
  computes `hot` from the same direction. Direction order matches BUI: W, E,
  S, N, NW, NE, SW, SE.
- `on_frame` reads the real pointer position through
  `BK_window_wm_get(win, "pointer", ...)`. When it changes, the selected index
  is synchronized with the pointer direction through shared
  `pie_pointer_slot()` (outside the `12 * scale` dead zone); synthetic
  `BK_motion()` does not move the real pointer, so keyboard selection is not
  overwritten. Native clicks still pick the item from press coordinates inside
  `pie_press()`.
- Mouse selection arrives through `BKMenuSpec.fn` / `on_item_pick()`, which
  stores the action (`Source`, `More`, `Back`) and its value. For `Source`,
  `accept_line()` copies the line into `selected_` unchanged, closes the
  popup, closes the window, `run()` returns `true`, and `main.cpp` prints the
  line and newline to stdout. On cancellation, focus loss, compositor surface
  close, or popup disappearance, `run()` returns `false` and the process exits
  with code 1.

## Indicator mode (`--indicator`)

- `Indicator` derives from `Launcher` with `tag = "indicator: "`. The
  constructor takes `IndicatorOptions { pie, command, interval_ms }` or the
  convenience `(apps, pie, command, interval_ms)` overload.
- `on_menu_open()` captures the command output, resets launcher navigation,
  marks the indicator as home, and starts collapsed with no popup. The
  collapsed custom root node draws the ring/title via `pie_draw_collapsed()`;
  `pie_title()` holds the latest formatted command output.
- Initial command output is captured by `capture_output()` via
  `run_shell_command_capture()`. Timer refreshes use asynchronous child state:
  `on_watch_tick()` starts `start_async_capture()` when due, then
  `poll_async_capture()` drains the nonblocking stdout pipe and reaps with
  `waitpid(..., WNOHANG)` on the shared `50ms` popup watcher without blocking
  the UI. Captures time out after 2 s by killing the process group; timed-out
  output is cleared. `refresh_output()` remains a synchronous direct-refresh
  path. Output is formatted via `indicator_format_output()`. When no capture
  is active, `reap_launched_children()` collects exited application children
  with nonblocking `waitpid(-1, ..., WNOHANG)` so the long-lived indicator
  does not accumulate zombies.
- Collapsed/expanded home rendering is owned by `Indicator::render_page()`:
  expanded home builds exactly three specs, `Theme: Dark`/`Theme: Light`
  (`PickKind::IndicatorTheme`), `Launcher` (`PickKind::IndicatorLauncher`), and
  `Restart` (`PickKind::IndicatorRestart`).
  Collapsed home closes popups and invalidates the custom root; expanded home
  calls `BK_open_pie()` with a null title and draws its title panel from the
  custom root via `pie_draw_title()` / `custom_expanded_title()`. Timer
  refreshes while expanded only update `pie_title_` and invalidate the root, so
  the popup node, branch callbacks, and selection are preserved without
  flicker; collapsed refreshes similarly skip redraw when the formatted text is
  unchanged.
- `activate_pick()` handles the theme branch with `toggle_theme()` (updates
  `options_.theme`, calls `pie_apply_theme()`, rerenders) and the launcher
  branch by clearing home state and delegating to `Launcher::render_page()`.
  The restart branch sets `restart_requested_`, closes the window, and after
  `run_window()` returns, `restart_process()` re-executes `/proc/self/exe` with
  `--indicator`, the current command/interval/theme/center/debug options, and
  the `O_CLOEXEC` lock is released for the new image. Other picks delegate to
  `Launcher::activate_pick()` for existing category, `All Apps`, paging, search,
  and app launch behavior.
- `handle_key()` overrides the launcher for indicator home and collapsed states:
  `Escape`/`Ctrl+C` call `dismiss()`, which collapses; while collapsed all
  other keys are ignored; while expanded home only navigation/accept keys are
  handled (no hidden search); when navigated into the launcher, normal
  `Launcher::handle_key()` behavior is reused.
- `dismiss()` calls `collapse_indicator()` instead of closing. This makes
  focus loss, popup watcher loss, collapsed outside click, and `SIGUSR1`
  collapse the indicator while keeping the process alive. `finish_app_pick()`
  also collapses instead of closing.
- `apply_input_region()` converts raster-pixel geometry from BUI (which uses
  buffer pixels, scaled by `BK_scale()` in normal integer-scale use) to
  surface-local units for `wayland_set_window_input_region()`: expanded mode
  covers the output; collapsed mode covers the fitted ring and title with a
  small pad.
- `Indicator::run()` calls `run_window("Indicator")`. The layer uses
  on-demand keyboard interactivity (`2`) rather than exclusive.

## Single instance (`instance.cpp`)

- Lock file path: `$XDG_RUNTIME_DIR/bui-pie-launcher.lock`; if the variable is
  unset, `/tmp/bui-pie-launcher-<uid>.lock`.
- Indicator mode uses `$XDG_RUNTIME_DIR/bui-pie-launcher-indicator.lock` (or
  `/tmp/bui-pie-launcher-<uid>-indicator.lock`). This keeps the persistent
  indicator independent from normal launcher/chooser single-instance behavior;
  both can run at once.
- `open(O_CREAT|O_RDWR|O_CLOEXEC, 0600)`, `flock(fd, LOCK_EX|LOCK_NB)`.
- On success, the current process PID is written to the file.
- If the lock is held, the process does not create a window. A normal launcher
  invocation (without `--chooser`) calls `signal_running_instance()` with the
  owner PID and then exits with code 0. Toggle behavior: the running instance
  receives `SIGUSR1` and dismisses its open overlay, so pressing the launcher
  hotkey again closes it.
- `signal_running_instance()` accepts only a complete numeric PID greater than
  1 that differs from the caller. When `/proc` is available, it verifies that
  the target process belongs to the current user (`/proc/<pid>/status` `Uid`)
  and is `bui-pie-launcher` (`/proc/<pid>/comm` or `/proc/<pid>/cmdline`
  basename, allowing the 15-character `comm` truncation) before sending
  `kill(pid, SIGUSR1)`. If `/proc` is unavailable it falls back to `kill()`,
  which still enforces permissions and reports `ESRCH`/`EPERM`.
- `--chooser` keeps the old conflict behavior: it does not signal the active
  instance, does not close it, and exits immediately with code 1. With
  `--debug`, lock contention prints the owner PID and whether `SIGUSR1` was
  delivered.
- `--indicator` lock contention calls `handle_indicator_conflict()`: it never
  signals the running indicator and exits immediately with code 1 (with debug
  diagnostics identifying the owner PID).
- `flock` is released by the kernel on process exit/crash. `O_CLOEXEC` and
  closing the fd in the `fork` child guarantee launched applications do not
  hold the lock.

## Build (`Makefile`, `scripts/build-bui.sh`)

- `make` / `make all`:
  - if `.deps/BUI/CMakeLists.txt` is missing, `scripts/build-bui.sh` clones
    `https://github.com/ppmpreetham/BUI.git` and checks out the default pinned
    `BUI_REF` `44946768864edc0f58f87c9d980911777ccf979a` (overridable via
    `BUI_REPO`, `BUI_REF`, `BUI_DIR`);
  - `scripts/build-bui.sh` configures CMake+Ninja and builds targets
    `bui_kit bui_gpu bui_core` in `.build/bui` (`BUI_BUILD_PYTHON_BINDINGS=OFF`
    and optional GPU/images/video/shell/a11y disabled);
  - C++ objects are built in `.build/obj` with `-std=c++20 -Wall -Wextra -O2`;
  - linking uses `-Wl,--start-group libbui_kit.a libbui_gpu.a libbui_core.a
    -Wl,--end-group -ldl -lm -lpthread`, plus `WAYLAND_COMPAT_LDFLAGS`
    (`-Wl,--wrap=wayland_dynload_client_init`) for the compatibility shim.
- HiDPI scaling: BUI's Wayland host binds `wl_compositor` v6 and then waits for
  `wl_surface.preferred_buffer_scale`; compositors such as driftwm advertise
  v6 but only send output scale, leaving BUI at buffer scale 1 and producing a
  blurry upscaled surface. `src/wayland_compat.cpp` clamps the advertised
  compositor version to 5, so BUI reads `wl_output.scale`, allocates a native
  resolution buffer (`2560x1440` at scale 2) with `set_buffer_scale(2)`, and
  scales input coordinates consistently. `BUI_UI_SCALE` can still override UI
  density on top of the output scale. The shim includes BUI's internal
  `kit/extern/wayland_dynload` header and uses the linker wrap symbol; both are
  checked against the pinned BUI version. It relies on BUI registering its
  registry listener as the first `wl_proxy_add_listener` call after
  `wayland_dynload_client_init()`. Only integer output scales are handled;
  fractional scales (`1.25`, `1.5`, `1.75`) are not supported by BUI's native
  Wayland host.
- `wayland-protocols`: if `pkg-config --exists wayland-protocols` fails,
  version 1.45 is downloaded to `.deps/wayland-protocols-1.45` and a local
  `.pc` is generated in `.deps/pkgconfig`. Requires `curl`, `tar`, and
  `wayland-scanner`; system Wayland development packages are not required.
- BUI loads Wayland/X11 dynamically via `dlopen`, so the application links
  only against the C/C++ runtime.
- `make static` creates `bin/bui-pie-launcher-static`: the same link with
  `-static -s`. Result: a stripped static ELF ~6.5 MB with no dynamic section
  (`ldd` reports `not a dynamic executable`).
- Static build limitations:
  - the linker warns about `dlopen` from BUI in static glibc (a BUI property:
    it loads Wayland/X11 via `dlopen`; removing the warning would require
    changing BUI); the launcher code does not use `getpwuid` — the home
    directory comes from `HOME` or `/etc/passwd`;
  - libraries loaded via `dlopen` — `libwayland-client.so.0`,
    `libwayland-cursor.so.0`, `libxkbcommon.so.0` (and `libX11.so.6` for X11) —
    must still exist on the system;
  - static glibc + `dlopen` works reliably on a compatible glibc system; for
    distribution on another distro, a dynamic build or building on the target
    machine is preferable.
- `make clean` removes objects and both binaries; `make distclean` also
  removes `.build`, `.deps`, and `bin` (the next `make` clones BUI again);
  `make update-bui` fetches the configured `BUI_REF`, checks out detached HEAD,
  and rebuilds.
- `make install` (`PREFIX ?= $(HOME)/.local`, `BINDIR ?= $(PREFIX)/bin`,
  `DESTDIR` supported) installs `bui-pie-launcher`; `scripts/install.sh` is a
  wrapper. `make uninstall` removes the installed file.
- `make test-sanitize` rebuilds tests with
  `-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer`, runs them,
  and cleans objects.
- The version is set in `Makefile` (`VERSION ?= 0.1.0`) and passed to
  `src/cli.cpp` via `-DBUI_PIE_LAUNCHER_VERSION`.
- `BUI=/path` / `make BUI_DIR=...` allows using an existing BUI checkout
  instead of `.deps/BUI`.
- Project license: `GPL-3.0-or-later` (compatible with BUI's license;
  `LICENSE` is copied from BUI).

## Tests

- `make test` builds `.build/ui_test` from `tests/*.cpp` and runs it. Tests
  are split into `test_text_util`, `test_core`, `test_launcher`,
  `test_chooser`, `test_cli`, `test_indicator`, and `test_boundaries`; shared
  `tests/test_support.hpp` contains helpers and compatible field access
  through `private/protected public`.
  Tests disable BUI animations through `BK_set_animations(0)` so pie item
  geometry is final immediately.
- `make test-sanitize` runs the same tests under ASan/UBSan.
- Coverage:
  1. `Escape` via `BK_key` closes the popup and sets `closed`;
  2. focus loss closes only after a preceding focus-in;
  3. `watch_popups` closes the overlay when popup count is zero;
  4. entering a category, `Back` returning to the root without launching,
     re-entering, and selecting `Other → Probe` really launches a detached
     process;
  5. launcher search: filtering applications, root categories, and `All Apps`
     by case-insensitive UTF-8 substring, category-before-application ordering,
     opening categories and `All Apps` from results with query clearing,
     `BackSpace`, `Ctrl+U`, `Nothing found`, `↓` and launching the selected
     application, searching from a category and returning to it, `BackSpace`
     on an empty query, search pages with `More`/`Back`, native clicks, center
     dead-zone clicks toggling hidden/visible branches, and drag moving the pie
     without selecting, toggling, or closing;
  6. chooser: native pie opening, case-insensitive UTF-8 filtering,
     `BackSpace`, `↑`/`↓`, `Home`/`End`, three-page lists with `More` and
     `Back` (including keyboard and native `BK_press()`), `Enter`, `Esc`, empty
     result, cancellation via watcher and focus, pointer selection sync, center
     click branch toggling, and center press/drag clamping without closing;
  7. `InstanceLock`: first instance acquires the lock, second is rejected,
     the lock is available again after release; `is_mono_icon("LOOP_BACK")`
     and `is_mono_icon("PLUS")` checks;
  8. indicator: duration and CLI parsing, command capture/timeout/formatting,
     initial collapsed branchless state with command output, three indicator
     root branches, live dark/light theme toggle, launcher entry and app launch,
     restart request and argument preservation, in-place expanded title refresh
     without popup recreation, and non-blocking async capture/timeout,
     `Escape`/`Ctrl+C` collapse without closing, collapsed key ignoring,
     interval-gated refresh, focus/popup/`SIGUSR1`/outside-click collapse without
     closing, timer rescheduling after popup-loss and signal collapse, reaping
     launched children, and independent indicator lock/conflict behavior;
  9. boundary fitting: a pie that fits keeps the pointer anchor, long labels
     at left/right/top/bottom edges stay inside the output in both launcher
     and chooser, page changes refit the center, pointer-direction selection
     uses the fitted center, dragging a long-label pie clamps it inside the
     output, a collapsed pie can move close to the output edges and renders
     its ring without a popup, and expanding pushes it back inward inside the
     output.
- Live verification in niri:
  - environment: `WAYLAND_DISPLAY=wayland-1`,
    `XDG_RUNTIME_DIR=/run/user/1000`,
    `NIRI_SOCKET=/run/user/1000/niri.wayland-1.13099.sock`;
  - `niri msg layers` should show `Namespace: "bui-pie-launcher"`,
    `Keyboard interactivity: exclusive`;
  - a second `--debug` launch prints
    `another instance is already running (pid ...)` and exits;
  - the static binary was also verified in a live niri session;
  - `scripts/demo.sh` in a live session shows a chooser with the native
    launcher appearance;
  - after tests, verify there are no leftover processes or layer surfaces.
- `Mod+D` in `/home/user/.config/niri/config.kdl` runs
  `/home/user/bui-pie-launcher-cpp/bin/bui-pie-launcher`; after editing the
  config run `niri msg action load-config-file`.
