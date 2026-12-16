#!/bin/sh
# Build the sample folder used for the landing page screenshots.
# usage: docs/mkdemo.sh [-g] [dir]     (dir defaults to /tmp/n3-demo)
# -g also makes it a git repository with staged, changed, untracked and unpushed
# work, for the Git shot (nnn -G). Shots without -G show no sign of it, but
# shots with hidden files list .git, so build those without -g.
# Needs sqlite3 and tar; plutil (macOS) for the plist, ffmpeg for tone.mp3.
# Wait 5 minutes before a shot, else every row has the clock. Then touch a file or two.

git=
[ "$1" = -g ] && { git=1; shift; }
dir=${1:-/tmp/n3-demo} docs=$(cd "$(dirname "$0")" && pwd)
[ -e "$dir" ] && { echo "mkdemo: $dir exists" >&2; exit 1; }
mkdir -p "$dir" && cd "$dir" || exit 1

mkdir -p backups launch music photos scripts project/src project/docs project/tests project/.github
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

cp "$docs/m42.jpg" m42.jpg
# a launch sequence for the thumbnail grid of the P preview pane, 9 frames fill it.
# The photos are local only (docs/images is ignored by git), so launch/ may stay empty
for n in 01 08 10 11 12 13 15 16 17; do
	cp "$docs/images/artemis-$n.jpg" launch/ 2>/dev/null
done

# something in the folders, so D has sizes to show
for n in 1 2 3; do cp m42.jpg photos/IMG_000$n.jpg; done
[ -f tone.mp3 ] && for n in 1 2 3 4; do cp tone.mp3 music/track$n.mp3; done
for n in 1 2 3; do cp project.tar.gz backups/project-$n.tar.gz; done

# older dates for the listing. The clock also follows ctime, hence the wait above
i=0
for f in backups launch changelog.md data.json invoice.pdf main.py music photos project project.tar.gz recipes.db resume.docx server.log settings.plist tone.mp3 scripts budget.csv; do
	i=$((i+1))
	[ -e "$f" ] && touch -t "2025$(printf '%02d' $((1+i%11)))$(printf '%02d' $((3+i*2%24)))0$((i%9+1))$(printf '%02d' $((i*7%60)))" "$f"
done
if [ -n "$git" ]; then
	g() {
		git -c user.name=demo -c user.email=demo@example.com -c commit.gpgsign=false \
			-c core.hooksPath=/dev/null -c core.excludesFile=/dev/null "$@"
	}
	g init -q -b main && g add -A && g reset -q budget.csv && g commit -qm one || exit 1
	# an upstream two commits behind, without a remote to push to
	g remote add origin ./none
	g update-ref refs/remotes/origin/main HEAD
	g branch -q -u origin/main
	g commit -qm two --allow-empty
	g commit -qm three --allow-empty
	printf '{"name":"demo","version":"1.3.0","features":["preview","git","plugins"],"debug":false}\n' >config.json
	echo '- tea' >>notes.txt
	echo new >readme.txt
	g add readme.txt
fi
echo "mkdemo: created $dir"
