trap '' INT; export QT_QPA_PLATFORM=offscreen; cd /home/claude/ddj1000-box
LD_PRELOAD=/tmp/b/nr.so timeout ${2:-250} /tmp/b/montest --gtest_filter="$1" </dev/null > /tmp/b/t.txt 2>&1; echo rc $?
grep -E "^\[|Failure|mondjmoteur_test|FATAL" /tmp/b/t.txt | tail -${3:-50}
