#!/bin/sh
# Copy the plugins we use from plugins/ to the nnn plugin folder.
# plugins/ stays the full upstream set: list upstream plugins to install below; plugins/amazebb is copied whole.
# Usage: ./install-plugins.sh [-c] [DEST]   (default: ~/.config/nnn/plugins)
#   -c  delete the whole plugin folder first (asks to confirm), then install

set -eu

clean=0
if [ "${1:-}" = "-c" ]; then
	clean=1
	shift
fi

src=$(cd "$(dirname "$0")" && pwd)/plugins
dest=${1:-${XDG_CONFIG_HOME:-$HOME/.config}/nnn/plugins}

# Required first (dotfiles nnn or our plugins call by name): .nmv batch rename, .pluglist and README.md for
# the ; Tab list. Dropped as optional: .cbcp and .ntfy (only with -x),
# the upstream .npreview (ours is plugins/amazebb/npreview, installed as .npreview) and .iconlookup (only with NNN_ICONLOOKUP, which we leave off).
keep='
.nmv
.nnn-plugin-helper
.pluglist
README.md
getplugs
diffs
'

if [ "$clean" = 1 ] && [ -d "$dest" ]; then
	case $dest in / | "$HOME" | "$HOME/") echo "refusing to delete $dest" >&2; exit 1 ;; esac
	printf 'delete %s and everything in it? [y/n] ' "$dest"
	read -r ans
	[ "$ans" = y ] || { echo "aborted"; exit 1; }
	rm -rf "$dest"
fi

# Our own plugins: the whole plugins/amazebb folder
mkdir -p "$dest/amazebb"
cp -pR "$src/amazebb/." "$dest/amazebb/"
# nnn looks for .npreview at the top of the folder
cp -p "$src/amazebb/npreview" "$dest/.npreview"

for f in $keep; do
	mkdir -p "$dest/$(dirname "$f")"
	cp -p "$src/$f" "$dest/$f"
done

echo "installed $(echo "$keep" | grep -c .) plugins and plugins/amazebb to $dest"
