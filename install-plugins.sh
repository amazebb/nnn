#!/bin/sh
# Copy the plugins we use from plugins/ to the nnn plugin folder.
# plugins/ stays the full upstream set; add a name to the list to install more.
# Usage: ./install-plugins.sh [DEST]   (default: ~/.config/nnn/plugins)

set -eu

src=$(cd "$(dirname "$0")" && pwd)/plugins
dest=${1:-${XDG_CONFIG_HOME:-$HOME/.config}/nnn/plugins}

keep='
preview-tui
ghostty/preview-ghostty-close.applescript
ghostty/preview-ghostty-run.sh
ghostty/preview-ghostty-split.applescript
fzplug
autojump
bb-z
bb-rex
.cbcp
.nmv
.ntfy
.npreview
.pluglist
.iconlookup
.nnn-plugin-helper
README.md
getplugs
fzcd
fzopen
fzhist
gitroot
chksum
dups
diffs
cbcopy-mac
cbpaste-mac
ipinfo
'

for f in $keep; do
	mkdir -p "$dest/$(dirname "$f")"
	cp -p "$src/$f" "$dest/$f"
done

echo "installed $(echo "$keep" | grep -c .) plugins to $dest"
