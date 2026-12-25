Xvfb :77 -screen 0 1920x1080x24 >/dev/null 2>&1 & XP=$!; sleep 1; export DISPLAY=:77
cd /home/claude/ddj1000-box
MONDJ_STEMS_ESSAI=copie LD_PRELOAD=/tmp/b/nr.so HOME=/tmp/set /tmp/b/monmixxx --settings-path /tmp/set/ --resource-path res/ --log-level info "/tmp/ch/é s44100.mp3" /tmp/ch/s.flac > /tmp/b/app.txt 2>&1 & P=$!
sleep 14; for i in 1 2 3; do xdotool key Escape; sleep 2; done; xdotool mousemove 900 549 click 1; sleep 25; import -window root /tmp/b/s2.png
WID=$(xdotool search --name "DDJ-1000BOX" | tail -1); xdotool mousemove 900 500 click 1; sleep 1; xdotool key ctrl+p; sleep 6; import -window root /tmp/b/s3.png; xdotool key Escape; sleep 1; kill -TERM $P; xdotool key ctrl+q; sleep 2; xdotool key Return; for i in $(seq 1 20); do kill -0 $P 2>/dev/null || break; sleep 1; done; kill -0 $P 2>/dev/null && echo "encore ouvert" && kill -9 $P; wait $P; echo rc $?; kill $XP
