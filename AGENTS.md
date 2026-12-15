# amazebb nnn

- Personal fork of [jarun/nnn](https://github.com/jarun/nnn) on branch **`amazebb`**. 
- `nnn -V` is **`5.3-amazebb`**. 
- License stays BSD 2-Clause. 
- Human-facing delta: the **`CHANGES`** section of `nnn.1` (one row per change, naming the manual section that explains it). `FORK.md` keeps only maintainer notes (upstream sync, build, preview plugin) and the Keys / Options / Requirements tables the site pulls in. A new user-facing change gets a `nnn.1` section and a `CHANGES` row, not a `FORK.md` section.

This file is the session brief. Keep it current: when a durable project fact changes, add or edit a **markdown bullet** here.

## Layout

- Source of truth is this git tree (`src/nnn.c`, `src/nnn.h`, `plugins/`, `Makefile`).
- Install: `make deploy` → `PREFIX=$HOME/.local`, `O_NERD=1`. Binary `~/.local/bin/nnn` (previous copy `nnn.bak`), man + zsh completion under `~/.local/share/`.
- No binary is provided; `make deploy` builds from source and needs `make`, a C11 compiler, `git`, ncurses headers, `install`/`cp`/`grep`/`cut` (`pkg-config` optional) and a Nerd Font. On macOS: `xcode-select --install` and `brew install font-symbols-only-nerd-font`. Keep this in `FORK.md` (Requirements) and the page Install section.
- nnn does **not** load plugins from this tree. After editing `plugins/amazebb/preview-tui` or `plugins/amazebb/.ghostty/preview-ghostty-*`, copy them to `~/.config/nnn/plugins/` (keep the `amazebb/` and `.ghostty/` subdirs).
- `plugins/` keeps the full upstream set; our own plugins go in the **`plugins/amazebb/`** sub-folder (self-contained `sh` scripts, like `amazebb/z`; to reuse a script from `~/.local/share/scripts/bin` as a plugin, make `plugins/amazebb/name` a thin wrapper that `exec`s it, so there is one source of truth). Install with `./install-plugins.sh`: it copies all of `plugins/amazebb/` plus the upstream names listed in it (edit that list to add one); it copies only, never prunes. It also installs `amazebb/npreview` as `.npreview` (the `P` text previewer, see below).
- Launcher **`n3` is not in this repo.** Edit only `/Users/boris/.local/share/scripts/bin/n3` (symlink `~/.local/bin/n3`). Alias `n='source …/n3'` so zsh `NOMATCH` applies — never unmatched globs in sourced `n3`.
- `n3` default: `nnn -dmIyGA` with `NNN_FIFO=$TMPDIR/nnn-fifo.$$` (number suffix: `amazebb/preview-tui` keys its state files on it). **`n3 -t`** / **`N3_TMUX=1`** wraps tmux; otherwise Ghostty native split.

## Constraints

- Upstream sync: local `master` mirrors `upstream/master` (ff-only, never commit); merge `master` into `amazebb`. Steps in `FORK.md`. Version string is `VERSION` in `src/nnn.c`.
- Fold features into `src/nnn.c` / `src/nnn.h`. Do not re-apply compile-time user patches (gitstatus is already in-tree).
- Ghostty preview uses **checked-in** helpers only, under `plugins/amazebb/.ghostty/`: `preview-ghostty-split.applescript`, `preview-ghostty-run.sh`, `preview-ghostty-close.applescript`. Never generate AppleScript or shell on the fly.
- Rex preview: `rex split` + `rex block close <id>` from `amazebb/preview-tui` (id in `$TMPDIR/n3-preview-tui-rexid.*`); chafa runs as `chafa -f kitty`. Close by block id only.
- Close Ghostty preview **by terminal id only**. Never close other splits in the tab (that kills unrelated panes).
- Images: `NNN_IMGVIEWER` (default **chafa**, or `viu`; the other is the fallback), then `kitty icat` if kitty runs. Image preview prints an `exiftool` EXIF caption on the bottom rows (`NNN_PREVIEWEXIF=0` disables; viewers shrink by `CAPROWS`). RAW files: `exiftool -b -PreviewImage`, else `sips`, cached as `.jpg` in `NNN_PREVIEWDIR`. Video: `mpv --vo=kitty --profile=sw-fast --vo-kitty-use-shm=no --really-quiet`.
- Web pages: `make docs` regenerates all five pages (`docs/changes.html`, `docs/install.html` and `docs/features.html` from `docs/changes.md`, `docs/install.md` and `docs/features.md` via the shared `docs/page.template.html`: the Keys/Options, Install and upstream Features pages the landing page links to). `docs/man.html` comes from `nnn.1` via `man2html` (shell `docs/man.template.html`); `docs/index.html` comes from `docs/index.md` via `md2html` (shell `docs/index.template.html`). Those, `docs/man.html`, `docs/index.html`, `docs/changes.html` and `docs/install.html` and `docs/features.html` are generated, untracked (`.gitignore`) and rebuilt by the `Pages` workflow (`.github/workflows/pages.yml`, which checks out the sitegen repo); never edit them. The tools and the shared theme live in the **sitegen** repo (no default path: `make docs` needs `SITEGEN=<path to the clone>` as an argument or environment variable; reference in its `docs/SITEGEN.md`). `make docs` copies the theme into `docs/`; nnn only keeps `docs/site.css` (headline flip, facts row) and the parts `docs/head.html`, `nav.html`, `foot.html`. `docs/index.md` is the landing page (a few short sections and two tables, no cards); `docs/changes.md` holds Keys and Options; `docs/install.md` holds Install (build), Requirements and Make targets; `docs/features.md` summarises the upstream README Features. Their tables are pulled from `FORK.md` sections (`{{include ../FORK.md#keys}}`, `{{table ../FORK.md#options}}`, `{{code ../FORK.md#requirements}}`), so edit those in `FORK.md`. Code spans like `NNN_PILL=0` / `-G` auto-link to man page anchors; `md2html` exits 1 on a dead link.
- Landing page screenshots: `docs/mkdemo.sh [dir]` builds the sample folder (default `/tmp/n3-demo`, photo from `docs/m42.jpg`); run nnn there with `COLUMNS=100 LINES=24` so popups fit, and keep the user name out of shots (the `f` stats popup prints it).
- `getplugs`: strip the `-amazebb` suffix from `nnn -V` before fetching a jarun tag.

## Current behavior (bullets)

Behavior is documented in `nnn.1` (CHANGES) and `src/nnn.c`; only the non-obvious rules are kept here.

- Mouse: a trackpad tap arrives as `BUTTONn_CLICKED` (press and release together), mapped to `_PRESSED` in `SEL_CLICK`. Wheel scrolling needs `NCURSES_MOUSE_VERSION > 1`; macOS system ncurses is 1, so on Darwin the `Makefile` links Homebrew ncurses when installed, else the system one (`O_BREWNCURSES=0` forces the system one). Options do not trigger a rebuild: `make -B` (`deploy` cleans first).
- Quick Look is the plugin `amazebb/ql` (`;l`, bound in `n3` as `l:-amazebb/ql`), not built in.
- In `$HOME`, git (`-G`, `i`) uses the bare `~/.dotfiles` repo.
- Top-line git segment: summary and tracked flag come from `zsh -f -c 'source …/site-functions/dotfiles/dotfiles --print-status'` via fork/exec argv; no segment if that file is missing.
- `NNN_FCOLORS` slots 13/14 are the detail time/size colors; icon pairs start at `C_SIZ + 1`.
- macOS `f` stats: Homebrew GNU `stat` if `…/coreutils/libexec/gnubin/stat` exists, else `/usr/bin/stat -x`.
- `o` open with runs via `spawn()` without a shell (no aliases/functions); Gui detaches stdin (`F_NOSTDIN`) so a stray terminal app cannot steal keystrokes.
- Choice prompts opt in through the `is_choice_prompt()` list in `nnn.c`: add a message id there to render it as pills. Prompts built at run time (sort: `build_sortprompt()` into `sortprompt`; time type: `timeprompt`) are static buffers matched by pointer in the same function, with the current choice in `[...]` as the default pill; `'^T'` in a spec is Ctrl+T.
- Pills are tight: `pill_open()`/`pill_close()` add no padding inside the caps, only one gap cell after the closing cap; width checks count the caps and that gap (`+ 3`), not padding. Trim a message's own trailing space before drawing it in a pill. `pill_open()` uses the current colour; `pill_open_pair()`/`pill_close_pair()` take a colour pair (0 keeps the current one). The `'Enter' to continue` pill is drawn with raw escapes in `spawn()` (curses is suspended), so mirror pill style changes there.
- Context clicks look up `ctxend[]`, the column `redraw()` ended each context at: change their look in `redraw()` only (`mincol` there still counts their widths).
- Ghostty preview leaves id files under `$TMPDIR/n3-preview-tui-ghosttyid.*`.
- Built-in preview pane (`P`) needs `PREVIEW_FITS` (width ≥ `MIN_PREVIEW_COLS`, so 85 columns); `redraw()` and `preview_pane()` share it, and `P` says so when too narrow.
- Images in the `P` pane: `preview_pane()` only queues them; `img_draw()` runs chafa before each `get_wch()` in `nextsel()` and `filterentries()`, writing past curses; it polls stdin with the chafa pipe and returns on a key, leaving chafa running until `redraw()` kills it. RAW files (exiftool first), PDF/HEIC/BMP (`sipsexts`, sips only) and video (`videoexts`, an ffmpeg frame) go through `sh -c CONV_SCRIPT` (into `convtmp` under `$TMPDIR`, removed by the script or `img_reap()`). The last `IMG_CACHE` outputs are kept in memory until `redraw()` sees `P` off. `redraw()` keeps the old image up when another is queued (swapped in one write, no flicker), else it, popups and `exitcurses()` call `img_clear()`: add it to any new path that draws over the pane.
- `P` runs `.npreview` (plugins folder) before any built-in preview, images included; if it prints nothing, `preview_pane()` falls through to the built-in one. A plugin line wrapped in `ESC[1m`…`ESC[0m` is drawn bold; no other escapes are understood.
- Archives in the `P` pane: `preview_archive()` reads names from `tar -tf` (or `unzip -Z1`) until the pane is full, then kills it; a failure falls through to `[binary SIZE]`.
- du (`D`, du mode): `^C` sets `g_state.interrupt`; `readdir` loops, `dirwalk()` and `du_worker_loop()` all check it, so queued tasks drain without disk access. The `^C aborts` hint goes through `printmsg()` (pill).
- zoxide: plugin `amazebb/z` (`;a`, bound in `n3`); the chosen dir is recorded with `zoxide add` and sent as `0c<dir>` to `NNN_PIPE`.
- Icon colors in `icons.h` must be ≤ 226: the pair is `C_SIZ + 1 + color` (= `19 + color`) and pair 246 is `C_GIT`, so 227+ lands on a git pill pair (red background on the glyph).
- With `O_NERD`, Terminal.app on Darwin ≤ 24 brightens coloured text on the default background, so pill caps (glyphs) mismatch the body (background). `at256_setup()` (end of `nnn.c`, with `#include <term.h>`, which must stay last: its macros break the rest of the file) overwrites the `setab` string returned by `tigetstr()` in place (assigning `set_a_background` is ignored by Homebrew ncurses 6; the new string must not be longer) to send colour 255 as `\e[48;5;256m`; `pair_init()` maps bg `-1` to 255 there. Never call `init_pair` directly; colour 255 is reserved as a background. Detection: `LC_TERM_PROGRAM`/`LC_OS` (ssh) else `TERM_PROGRAM`/`uname`, same as zsh-prompt's `_AT256`.
- Display toggles (`I` `M`; `y` and `Y` show no message) set `noticeredraw` next to their `gitstat_notice`; any other notice makes the message timeout reload the directory (`Ctrl+L`), which would drop `D` totals. The timeout then returns `MSGDONE` (`KEY_MAX + 1`, `SEL_MSGDONE`: redraw only).
- Detail columns are `COL_GAP` apart. `redraw()` calls `set_fitcols()` (longest `detail_size()` in the directory, 0 drops the column; longest compact date when the clock is hidden) before `adjust_cols()`; `draw_line()` reuses that width. `set_fitcols()` measures again only when `ndents` differs from `fitcount` or `fitcount` is -1: set `fitcount = -1` in any new path that swaps entries or changes sizes without changing the count. `NNN_YOUNG=pill` reserves one more cell after the time (`capcols()`). With `NNN_YOUNG` `icon` or `pill` the hover marker has its own first column (`markcols()`). With `icon`, a braille blank (U+2800) follows the clock (`iconcols()`): it looks empty but keeps terminals from drawing the icon two cells wide, as a space would.
- Directory sizes: `I` cycles dirs + files, files only (`-I`), none; it wins over du sort; `D` (`dusz`) totals show even while dirs are hidden, until `I` is pressed (`cfg.hidedusz`), and the next `D` shows them again. A directory's own `st_size` is dimmed; `D` (`dusz`) and du-sort totals are not.
- Focus reload: `nextsel()` turns terminal focus reports (`?1004`) on only around its `get_wch()`, so prompts and child programs never receive them; a gain acts as `^L` only after a loss, and not with a filter, du mode or `D` totals.

## Commits

Conventional Commits. In chat, **`git cva`** means: inspect the repo, write the message, and create the commit (see user skill `git-cva` / rule `git-commits`).
