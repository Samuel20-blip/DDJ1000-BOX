Xvfb :78 -screen 0 1920x1080x24 >/dev/null 2>&1 & XP=$!; sleep 1; export DISPLAY=:78; (which openbox >/dev/null || apt-get install -y openbox >/dev/null 2>&1); openbox >/dev/null 2>&1 & sleep 1
cd /home/claude/ddj1000-box
MONDJ_STEMS_ESSAI=copie LD_PRELOAD=/tmp/b/nr.so HOME=/tmp/set /tmp/b/monmixxx --settings-path /tmp/set/ --resource-path res/ --log-level debug "/tmp/ch/é s44100.mp3" /tmp/ch/s.flac > /tmp/b/app.txt 2>&1 & P=$!
sleep 14; import -window root /tmp/b/a0.png; for i in 1 2 3; do xdotool key Escape; sleep 1; done
python3 - <<'X'
X
xdotool key Return; sleep 14; W=$(xdotool search --onlyvisible --name "DDJ-1000BOX|Mixxx" | tail -1); xdotool windowsize $W 1920 1040 windowmove $W 0 0; sleep 4; import -window root /tmp/b/a1.png; eval "$1"; import -window root /tmp/b/a2.png
kill -TERM $P; sleep 2; kill -9 $P 2>/dev/null; kill $XP
