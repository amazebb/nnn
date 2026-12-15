#!/bin/sh
# Build the sample folder used for the landing page screenshots.
# usage: docs/mkdemo.sh [dir]     (dir defaults to /tmp/n3-demo)
# Needs sqlite3 and tar; plutil (macOS) for the plist, ffmpeg for tone.mp3.
# Tip: run nnn with COLUMNS=100 LINES=24 so popups fit a narrow, short shot.

dir=${1:-/tmp/n3-demo} photo=$(cd "$(dirname "$0")" && pwd)/m42.jpg
[ -e "$dir" ] && { echo "mkdemo: $dir exists" >&2; exit 1; }
mkdir -p "$dir" && cd "$dir" || exit 1

mkdir -p backups music photos scripts project/src project/docs project/tests project/.github
printf '*.o\nbuild/\n.env\n' >project/.gitignore
echo '# Demo project' >project/README.md
printf 'all:\n\tcc -o demo src/main.c\n' >project/Makefile
echo MIT >project/LICENSE
echo 'int main(void) { return 0; }' >project/src/main.c
echo x >project/docs/guide.md
echo x >project/tests/run.sh
echo x >project/.github/ci.yml
tar -czf project.tar.gz project

for f in changelog.md todo.md invoice.pdf resume.docx main.py server.log readme.txt data.json; do echo x >"$f"; done
echo 'a,b' >budget.csv
printf 'Shopping list\n- coffee\n- oats\n' >notes.txt
echo '{"name":"demo","version":"1.2.0","features":["preview","git","plugins"],"debug":false}' >config.json

if command -v plutil >/dev/null; then
	plutil -create xml1 settings.plist
	plutil -insert Theme -string Solarized settings.plist
	plutil -insert FontSize -integer 14 settings.plist
	plutil -insert Autosave -bool YES settings.plist
fi

sqlite3 recipes.db "create table recipes(id integer primary key, name text, cuisine text, minutes int);
insert into recipes(name,cuisine,minutes) values
('Shakshuka','Middle Eastern',25),('Pad Thai','Thai',30),('Ramen','Japanese',45),('Margherita','Italian',20),
('Tacos al Pastor','Mexican',40),('Dal Tadka','Indian',35),('Ratatouille','French',50),('Bibimbap','Korean',30),
('Falafel','Middle Eastern',35),('Paella','Spanish',60),('Moussaka','Greek',70),('Pho','Vietnamese',55),
('Goulash','Hungarian',90),('Biryani','Indian',75),('Gnocchi','Italian',40),('Jollof Rice','West African',60),
('Gazpacho','Spanish',15),('Peking Duck','Chinese',120),('Pierogi','Polish',65),('Tagine','Moroccan',80);"

command -v ffmpeg >/dev/null && ffmpeg -v error -f lavfi -i "sine=frequency=440:duration=12" \
	-metadata title="Concert A" -metadata artist="n3 demo" -metadata album="Test Tones" \
	-metadata date=2026 -metadata genre=Electronic -metadata track=1 \
	-c:a libmp3lame -b:a 192k tone.mp3

cp "$photo" m42.jpg

# something in the folders, so D has sizes to show
for n in 1 2 3; do cp m42.jpg photos/IMG_000$n.jpg; done
[ -f tone.mp3 ] && for n in 1 2 3 4; do cp tone.mp3 music/track$n.mp3; done
for n in 1 2 3; do cp project.tar.gz backups/project-$n.tar.gz; done

# older dates, so only a few entries show the young clock
i=0
for f in backups changelog.md data.json invoice.pdf main.py music photos project project.tar.gz recipes.db resume.docx server.log settings.plist tone.mp3 scripts budget.csv; do
	i=$((i+1))
	[ -e "$f" ] && touch -t "2025$(printf '%02d' $((1+i%11)))$(printf '%02d' $((3+i*2%24)))0$((i%9+1))$(printf '%02d' $((i*7%60)))" "$f"
done
echo "mkdemo: created $dir"
