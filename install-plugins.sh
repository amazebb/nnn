#!/bin/sh
# Copy the plugins we use from plugins/ to the nnn plugin folder.
# plugins/ stays the full upstream set; add a name to the list to install more.
# Usage: ./install-plugins.sh [DEST]   (default: ~/.config/nnn/plugins)

set -eu

src=$(cd "$(dirname "$0")" && pwd)/plugins
dest=${1:-${XDG_CONFIG_HOME:-$HOME/.config}/nnn/plugins}

# Required first (dotfiles nnn or our plugins call by name): .nmv batch rename, .pluglist and README.md for
# the ; Tab list, .nnn-plugin-helper for fzcd and fzopen. Dropped as optional: .cbcp and .ntfy (only with -x),
# .npreview (nnn has a built-in previewer) and .iconlookup (only with NNN_ICONLOOKUP, which we leave off).
keep='
.nmv
.pluglist
README.md
.nnn-plugin-helper
preview-tui
ghostty/preview-ghostty-close.applescript
ghostty/preview-ghostty-run.sh
ghostty/preview-ghostty-split.applescript
fzplug
autojump
bb-z
bb-rex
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
