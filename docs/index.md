---
title: n3: a finer nnn
description: n3 is a personal fork of the nnn file manager with a preview pane, a refreshed interface and extra plugins.
intro: **nnn** is a fast, lightweight, customizable terminal file manager. This fork keeps everything [upstream](https://github.com/jarun/nnn) does and adds a preview pane, a polished interface and a few plugins.
---

<!-- Source of truth for the landing page text. Keys and options live on changes.md; the
requirements tables come from FORK.md. Build with `make docs` (see AGENTS.md). -->

## What this fork adds {#features}

Everything upstream does still works. The additions fall into four groups: a [preview pane](#preview), a [cleaner interface](#interface), [richer listings](#listings) and [plugins](#plugins). All keys and options are on the [changes page](changes.html); every change has a section in the [manual](man.html#changes).

## A preview pane {#preview}

Press <kbd>P</kbd> to see the hovered file beside the listing. The split fits the longest name, and a drawn image stays up while the next one loads, so moving through a folder does not flicker.

| File | Shown as |
| --- | --- |
| Images: PNG, JPEG, GIF, WebP, TIFF | pixels in kitty, Ghostty, WezTerm and Rex, coloured blocks elsewhere, drawn by `chafa` |
| Camera RAW, PDF, HEIC, BMP | the embedded or first-page image, through `exiftool` or `sips` (PDF, HEIC and BMP on macOS) |
| Video | a frame from three seconds in, through `ffmpeg` |
| Archives | the names inside, folders in bold |
| Folders | folders first, then files; hidden entries italic and dim |
| JSON, plist, Word, audio, SQLite | text from the `.npreview` plugin: a database shows its tables, columns and first rows |

A plugin named `.npreview` gets the first look at every file; a file it prints nothing for falls back to the built-in preview. See the [manual](man.html#preview-pane).

## A cleaner interface {#interface}

Rounded pills for contexts, the path, the status line and prompts. Help, stats and confirmations open as [floating windows](man.html#floating-windows), and the hovered row has a marker. Only the contexts in use are shown, and choice prompts are picked with the arrow keys. Details are under [appearance](man.html#appearance).

## Richer listings {#listings}

- A [detail view](man.html#display) with compact dates, young entries marked and a size column that fits its content.
- <kbd>D</kbd> sizes folders on demand, and <kbd>t</kbd> picks the [sort key](man.html#sorting).
- Git status symbols in the listing, the branch beside the path and a tracked-only view, in the [git view](man.html#git-status).

## Plugins {#plugins}

<kbd>;</kbd> opens the list of plugins. The fork adds these to the upstream set:

| Plugin | Does |
| --- | --- |
| `amazebb/z` | jumps to a directory from your zoxide list |
| `amazebb/cd` | goes to a typed or pasted path |
| `amazebb/finder` | jumps to a Finder sidebar favorite or a mounted volume (macOS) |
| `amazebb/ql` | opens the hovered file in Quick Look (macOS) |
| `amazebb/preview-tui` | native Ghostty and Rex splits with image, RAW and EXIF previews |
| `amazebb/chksum`, `amazebb/fzgit`, `amazebb/ip` | checksums, git log search, IP details |

## Keys and options {#more}

The new and changed keys, flags and environment variables are listed on the [changes page](changes.html). To install, see [install](install.html); for what nnn already does, see [features](features.html).
