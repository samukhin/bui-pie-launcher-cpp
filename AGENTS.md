# AGENTS.md

Guidelines and rules for working on `bui-pie-launcher-cpp`.

## Language and architecture

- The recommended approach for this launcher is **C++20 over the pure BUI C
  API** (`BK_*` from `kit/include/BUI_kit.h`). Do not add Python, Python
  bindings, Cython/ctypes layers, or other interpreters.
- BUI is mostly written in C (C11), so C++ here is a convenient wrapper (RAII,
  STL, strings) without losing native-code performance. Pure C is acceptable
  but offers no practical advantage; Rust/Go/other languages would require an
  extra FFI layer and make BUI C callbacks harder.
- Do not modify BUI sources. The Makefile automatically clones BUI into
  `.deps/BUI` and builds static libraries in `.build/bui`. The app-side
  `src/wayland_compat.{hpp,cpp}` shim depends on BUI's internal
  `wayland_dynload_client_init` symbol and `wayland_dynload_client` table;
  recheck it whenever `BUI_REF` is updated.
- Do not touch external directories (`/home/user/BUI`, the Python version,
  etc.) without an explicit request.

## Comments and documentation

- **There must be no comments in code.** This applies to `src/`, `tests/`,
  `scripts/`, and `Makefile`. The only exception is the shebang
  `#!/usr/bin/env ...` in shell scripts.
- Put important implementation details, architectural decisions, and
  limitations in `DOCS.md`, not in source files.
- Keep agent rules and general guidelines in `AGENTS.md`.
- Keep user documentation and run commands in `README.md`.

## Build

- The primary build system is `Makefile`. `scripts/build.sh`,
  `scripts/test.sh`, and `scripts/install.sh` are thin wrappers around `make`,
  `make test`, and `make install`. BUI is pinned by default to `BUI_REF` from
  `Makefile`; cloning and building BUI live in `scripts/build-bui.sh`. The
  version is set by `VERSION` in `Makefile`.
- `make` builds the dynamically linked `bin/bui-pie-launcher`.
- `make static` builds the statically linked and stripped
  `bin/bui-pie-launcher-static` (`-static -s`).
- Remember for fully static ELFs: BUI uses `dlopen` for Wayland/X11
  (`libwayland-client.so.0`, `libwayland-cursor.so.0`, `libxkbcommon.so.0`,
  and `libX11.so.6` for X11), so those system libraries are still required at
  runtime. Static glibc + `dlopen` is intended for a compatible glibc system;
  for distribution on another distro, prefer a dynamic build or building on
  the target machine.
- Do not install apt packages for the build. If `wayland-protocols` is missing
  from the system, `scripts/build-bui.sh` downloads it into `.deps/`.
- `cmake`/`ninja` may live in `$HOME/.local/bin`; the Makefile already adds
  that directory to `PATH`.

## Launcher functional rules

- Use only icons from the monochrome whitelist (`MONO_ICONS` / `mono_icon()`
  in `src/catalog.cpp`). Add new icons only after verifying that they are
  monochrome and exist in BUI.
- Preserve single-instance behavior: the GUI process must hold the `flock`
  lock on `$XDG_RUNTIME_DIR/bui-pie-launcher.lock` (fallback in `/tmp`). Child
  processes must not inherit the lock fd.
- Preserve dismissal on `Escape`, application selection, focus loss, and
  compositor surface close. Pressing or dragging the pie center dead zone must
  not select items or close the pie; a center click toggles branch visibility,
  and dragging it moves the pie within the output bounds without toggling.
  Collapsed mode uses ring/title fitting for edge movement; restoring branches
  must refit and push the center inward so all items fit.
- Preserve the `Back` button in submenus and pagination of long lists via
  `More` (at most 8 items per pie menu).
- Preserve launcher search: typing filters all applications, root categories,
  and `All Apps` by case-insensitive UTF-8 substring instead of triggering old
  BUI letter accelerators; selecting a category from results opens it and
  clears the query.
- Preserve indicator mode (`--indicator --command CMD --interval DURATION`): it
  starts collapsed and branchless with command stdout on its label, refreshes
  on the interval, expands on center click to theme-toggle, launcher, and
  restart branches, enters normal launcher navigation/branch behavior, and
  never closes from keyboard shortcuts; `Escape` and other dismiss paths
  collapse it while keeping the process alive. Timer refresh must stay
  non-blocking and update the label in place without recreating the expanded
  pie popup. Dismiss/collapse paths that keep the indicator alive must keep the
  popup-watch timer scheduled, and the persistent indicator must reap exited
  application children. The restart branch re-executes the indicator with its
  current options/theme. Keep indicator logic in
  `indicator.*`, and keep its instance lock separate so normal launcher/chooser
  runs coexist.
- Keep shared UTF-8 helpers, pie geometry/navigation/key parsing, page
  slicing, and boundary-safe center fitting in `text_util.*` and `pie_ui.*`,
  not duplicated in `ui.cpp`, `indicator.cpp`, and `chooser.cpp`. Apply the shared fitting on
  every launcher and chooser page render so coords used for drawing,
  highlighting, and pointer-direction selection stay identical.
- Keep the shared BUI window lifecycle, callbacks, layer-shell, timers, popup
  watcher, and closing in `pie_window.*`; `Launcher`, `Indicator`, and `Chooser`
  derive from `PieWindow` and do not duplicate it.
- Keep CLI parsing, help, and version in `cli.*`, not in `main.cpp`, so they
  are covered by tests.
- Do not bring back the monolithic `tests/ui_test.cpp`: keep tests split under
  `tests/` and shared helpers in `tests/test_support.hpp`.
- Launch applications only through `fork` + `setsid` + `execvp`, detaching
  stdin/stdout/stderr and closing inherited descriptors.
- After changing UI or logic, always run `make test`, and when possible verify
  in a live niri session and clean up leftover processes and layer-shell
  surfaces.

## Verification

- `make test` — headless checks (UTF-8, CLI/durations, Escape, focus, watcher,
  `Back`/`More`, search, indicator refresh/non-dismissal/theme/launcher/locks,
  edge fitting, application launch, `flock`, monochrome icons).
- `make test-sanitize` — the same checks with ASan/UBSan.
- `make install DESTDIR=...` / `./scripts/install.sh` — install verification.
- `make list` — discovered applications and commands output.
- `./bin/bui-pie-launcher-static --version` — static build verification.
