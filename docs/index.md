---
title: n3: a finer nnn
description: n3 is a personal fork of the nnn file manager with a refreshed interface, a preview pane with native macOS image drawing and extra plugins.
intro: **[nnn](features.html)** is a fast, lightweight, customizable terminal file manager, a binary under 200 KB on macOS. This fork keeps everything [upstream](https://github.com/jarun/nnn) does and adds a [cleaner interface](#interface), a [preview pane](#preview), [richer listings](#listings) and [plugins](#plugins). All keys and options are on the [changes page](changes.html) and in the [manual](man.html#changes).
---

<!-- Source of truth for the landing page text. Keys and options live on changes.md; the
requirements tables come from FORK.md. Build with `make docs` (see AGENTS.md). -->

## Cleaner Interface {#interface}

Rounded pills for contexts, the path, the status line and prompts. Help, stats and confirmations open as [floating windows](man.html#floating-windows), and the hovered row has a marker. Only the contexts in use are shown, and choice prompts are picked with the arrow keys. Details are under [appearance](man.html#appearance).

<div class="tabs">
<input type="radio" name="ui" id="ui-0" checked><label for="ui-0">List</label>
<input type="radio" name="ui" id="ui-1"><label for="ui-1">Plugins</label>
<input type="radio" name="ui" id="ui-2"><label for="ui-2">Sort</label>
<input type="radio" name="ui" id="ui-3"><label for="ui-3">Confirm</label>
<input type="radio" name="ui" id="ui-4"><label for="ui-4">Help</label>
<div class="tab-panels">
<figure class="shot tab-panel"><img class="th-light" src="img/ui-list-light.png" width="900" height="405" alt="nnn listing a folder: pills for the context and path on top, the status line below, the hovered row as a pill, light theme" loading="lazy"><img class="th-dark" src="img/ui-list-dark.png" width="900" height="405" alt="nnn listing a folder: pills for the context and path on top, the status line below, the hovered row as a pill, dark theme" loading="lazy"><figcaption>Pills for the context, path and status line, with the hovered row as a pill</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/ui-plugins-light.png" width="900" height="405" alt="nnn with the Select Plugin window open over the list, light theme" loading="lazy"><img class="th-dark" src="img/ui-plugins-dark.png" width="900" height="405" alt="nnn with the Select Plugin window open over the list, dark theme" loading="lazy"><figcaption>The plugin list opens in a rounded window with button pills</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/ui-sort-light.png" width="900" height="405" alt="nnn asking for a sort key with one pill per choice, light theme" loading="lazy"><img class="th-dark" src="img/ui-sort-dark.png" width="900" height="405" alt="nnn asking for a sort key with one pill per choice, dark theme" loading="lazy"><figcaption>Choices are pills: pick with Left and Right, or press the key</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/ui-trash-light.png" width="900" height="405" alt="nnn asking to trash a file in a red pill, light theme" loading="lazy"><img class="th-dark" src="img/ui-trash-dark.png" width="900" height="405" alt="nnn asking to trash a file in a red pill, dark theme" loading="lazy"><figcaption>Confirmations are single pills, and Esc cancels</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/ui-help-light.png" width="900" height="405" alt="the nnn help screen with bold keys in sections: navigation, contexts and filter, light theme" loading="lazy"><img class="th-dark" src="img/ui-help-dark.png" width="900" height="405" alt="the nnn help screen with bold keys in sections: navigation, contexts and filter, dark theme" loading="lazy"><figcaption>The help screen groups keys by task, with the keys in bold</figcaption></figure>
</div></div>

## Preview Pane {#preview}

Press <kbd>P</kbd> to see the hovered file beside the listing. The split fits the longest name, and a drawn image stays up while the next one loads, so moving through a folder does not flicker.

### Images, Books and Video {#native}

On macOS set `NNN_IMAGEIO=1` and `nnn` draws these itself with the system's own ImageIO and Quick Look, in kitty, Ghostty, WezTerm and Rex outside tmux. Apart from `ffmpeg` for video and the last row below, nothing else needs installing. Without it, or on other systems, `chafa` draws them, helped by the tools listed.

| File | macOS with `NNN_IMAGEIO=1` | Otherwise |
| --- | --- | --- |
| PNG, JPEG, GIF, WebP, TIFF, AVIF, JPEG XL | ImageIO | `chafa` |
| HEIC, BMP | Quick Look for HEIC, ImageIO for BMP | `chafa` with CoreGraphics, else `sips` (macOS) |
| Camera RAW | Quick Look | `exiftool`, else `sips` (macOS) |
| SVG | Quick Look | `chafa` |
| PDF, first page | Quick Look | `pdftoppm`, else `mutool` or `sips` |
| EPUB cover | Quick Look, also for Apple Books folders | `ebook-meta` from calibre, else `mutool` |
| Video, three seconds in | `ffmpeg`, drawn by ImageIO | `ffmpeg` |
| QOI, X3F, AZW3, AZW, MOBI | `chafa` | `chafa`, plus `exiftool`, `ebook-meta` or `mutool` |

The native drawing decodes folder thumbnails in parallel and shows every one that fits. An animated GIF hovered on its own plays, in terminals that support kitty animation. A file macOS cannot draw is tried again with `chafa`, and terminals without kitty graphics show colored blocks.

### Everything Else {#other-files}

| File | Shown as |
| --- | --- |
| Archives | the names inside, folders in bold |
| Other binaries | size, type from `file` and a hex dump |
| Folders | folders first in bold, then files. Hidden entries, when shown, are italic and dim. Folders with many images show [thumbnails](man.html#preview-pane) above the list. <kbd>Shift</kbd>+<kbd>Down</kbd>, <kbd>Shift</kbd>+<kbd>Up</kbd> and the wheel scroll them |
| JSON, plist, Word, audio, SQLite | text from the `.npreview` plugin: a database shows its tables, columns and first rows |

A plugin named `.npreview` gets the first look at every file. A file it prints nothing for falls back to the built-in preview. See the [manual](man.html#preview-pane).

<div class="tabs">
<input type="radio" name="pv" id="pv-0" checked><label for="pv-0">Image</label>
<input type="radio" name="pv" id="pv-1"><label for="pv-1">Thumbnails</label>
<input type="radio" name="pv" id="pv-2"><label for="pv-2">Folder</label>
<input type="radio" name="pv" id="pv-3"><label for="pv-3">Archive</label>
<input type="radio" name="pv" id="pv-4"><label for="pv-4">Database</label>
<input type="radio" name="pv" id="pv-5"><label for="pv-5">Audio</label>
<div class="tab-panels">
<figure class="shot tab-panel"><img class="th-light" src="img/preview-image-light.jpg" width="900" height="468" alt="nnn previewing a photo of the Orion Nebula with the file list beside it, light theme" loading="lazy"><img class="th-dark" src="img/preview-image-dark.jpg" width="900" height="468" alt="nnn previewing a photo of the Orion Nebula with the file list beside it, dark theme" loading="lazy"><figcaption>An image drawn in full color beside the list, in a terminal such as Rex, Ghostty or kitty</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/preview-thumbs-light.jpg" width="900" height="468" alt="nnn previewing a folder of launch photos as a grid of thumbnails with their names, light theme" loading="lazy"><img class="th-dark" src="img/preview-thumbs-dark.jpg" width="900" height="468" alt="nnn previewing a folder of launch photos as a grid of thumbnails with their names, dark theme" loading="lazy"><figcaption>A folder of photos shows as thumbnails sized to fill the pane</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/preview-folder-light.png" width="900" height="468" alt="nnn previewing a folder: folders first in bold, then files, light theme" loading="lazy"><img class="th-dark" src="img/preview-folder-dark.png" width="900" height="468" alt="nnn previewing a folder: folders first in bold, then files, dark theme" loading="lazy"><figcaption>A folder: folders first in bold, then files</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/preview-archive-light.png" width="900" height="468" alt="nnn previewing a tar.gz archive with the names inside, light theme" loading="lazy"><img class="th-dark" src="img/preview-archive-dark.png" width="900" height="468" alt="nnn previewing a tar.gz archive with the names inside, dark theme" loading="lazy"><figcaption>An archive lists what is inside</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/preview-sqlite-light.png" width="900" height="468" alt="nnn previewing a SQLite database with its table, columns and rows, light theme" loading="lazy"><img class="th-dark" src="img/preview-sqlite-dark.png" width="900" height="468" alt="nnn previewing a SQLite database with its table, columns and rows, dark theme" loading="lazy"><figcaption>A database shows its table, columns and rows</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/preview-audio-light.png" width="900" height="468" alt="nnn previewing an mp3 file with its format, tags and bit rate, light theme" loading="lazy"><img class="th-dark" src="img/preview-audio-dark.png" width="900" height="468" alt="nnn previewing an mp3 file with its format, tags and bit rate, dark theme" loading="lazy"><figcaption>Audio shows its tags, duration and bit rate</figcaption></figure>
</div></div>

## Richer Listings {#listings}

- A [detail view](man.html#display) with compact dates, young entries marked and a size column that fits its content.
- <kbd>D</kbd> sizes folders on demand, and <kbd>t</kbd> picks the [sort key](man.html#sorting). Choosing the current key again reverses it.
- A time sort mixes folders in with files. On macOS it can follow Finder's Date Added, and `NNN_ORDER="w:$HOME/Downloads"` keeps one folder that way.
- <kbd>Ctrl</kbd>+<kbd>K</kbd> [searches everything below](man.html#filters) the current directory as you type.
- Git status symbols in the listing, the branch beside the path and a tracked-only view, in the [git view](man.html#git-status).

<div class="tabs">
<input type="radio" name="ls" id="ls-0" checked><label for="ls-0">Git</label>
<input type="radio" name="ls" id="ls-1"><label for="ls-1">Detail</label>
<input type="radio" name="ls" id="ls-2"><label for="ls-2">Folder sizes</label>
<input type="radio" name="ls" id="ls-3"><label for="ls-3">Find below</label>
<div class="tab-panels">
<figure class="shot tab-panel"><img class="th-light" src="img/list-git-light.png" width="900" height="405" alt="nnn listing a folder in a git repository: branch and change counts on the top line, status marks beside changed files, light theme" loading="lazy"><img class="th-dark" src="img/list-git-dark.png" width="900" height="405" alt="nnn listing a folder in a git repository: branch and change counts on the top line, status marks beside changed files, dark theme" loading="lazy"><figcaption>Git status on the top line and beside changed files. Press i to cycle it on, tracked files only, and off</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/list-detail-light.png" width="900" height="405" alt="nnn in the detail view with dates, permissions and sizes, light theme" loading="lazy"><img class="th-dark" src="img/list-detail-dark.png" width="900" height="405" alt="nnn in the detail view with dates, permissions and sizes, dark theme" loading="lazy"><figcaption>The detail view: compact dates, a clock on young entries, permissions with M and a size column that fits</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/list-du-light.png" width="900" height="405" alt="nnn with sizes shown for folders after pressing D, light theme" loading="lazy"><img class="th-dark" src="img/list-du-dark.png" width="900" height="405" alt="nnn with sizes shown for folders after pressing D, dark theme" loading="lazy"><figcaption>D sizes folders on demand</figcaption></figure>
<figure class="shot tab-panel"><img class="th-light" src="img/list-find-light.png" width="900" height="405" alt="nnn finding files below the current folder: the typed text at the top, matching paths in the subfolders listed under it, light theme" loading="lazy"><img class="th-dark" src="img/list-find-dark.png" width="900" height="405" alt="nnn finding files below the current folder: the typed text at the top, matching paths in the subfolders listed under it, dark theme" loading="lazy"><figcaption>Ctrl+K finds everything below as you type</figcaption></figure>
</div></div>

## Plugins {#plugins}

<kbd>;</kbd> opens the list of plugins. The fork adds these to the upstream set:

| Plugin | Does |
| --- | --- |
| `amazebb/z` | jumps to a directory from your zoxide list |
| `amazebb/finder` | jumps to a Finder sidebar favorite or a mounted volume, and ejects volumes (macOS) |
| `amazebb/copy` | copies the selected or hovered files to the clipboard, to paste into Messages (macOS) |
| `amazebb/ql` | opens the hovered file in Quick Look (macOS) |
| `amazebb/fz` | searches the text in the current directory with `ripgrep` and `fzf`, through a `fz` script kept outside this repository |
| `amazebb/preview-tui` | native Ghostty and Rex splits with image, RAW and EXIF previews |
| `amazebb/chksum`, `amazebb/fzgit`, `amazebb/ip` | checksums, git log search, IP details |

## Keys and Options {#more}

The new and changed keys, flags and environment variables are listed on the [changes page](changes.html). To install, see [install](install.html). For what nnn already does, see [features](features.html).
