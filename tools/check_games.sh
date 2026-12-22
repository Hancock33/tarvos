#!/bin/sh
# Plays each game for a while with nobody at the pad and checks its speed,
# sound, picture and save states. Run it on the Pi or the Deck itself, with no
# other game running:
#
#   sh check_games.sh /userdata/roms/saturn/*.chd
#   SECONDS_EACH=60 RENDERERS=opengl sh check_games.sh game.chd
#
# The last line says how many failed, and so does the exit code (0 = none).

# Batocera packages from before the rename call the program yabasanshiro
if [ -z "$BIN" ]; then
  for BIN in /usr/bin/tarvos/tarvos /usr/bin/yabasanshiro/tarvos /usr/bin/yabasanshiro/yabasanshiro; do
    [ -x "$BIN" ] && break
  done
fi
SECONDS_EACH=${SECONDS_EACH:-90}
RENDERERS=${RENDERERS:-"opengl vulkan"}
LOG=${LOG:-/tmp/check_games.log}
export DISPLAY="${DISPLAY:-:0}"

if [ $# -eq 0 ]; then
  echo "Usage: sh check_games.sh GAME..."
  exit 2
fi
if [ ! -x "$BIN" ]; then
  echo "No emulator at $BIN. Set BIN to where it is."
  exit 2
fi

: > "$LOG"
total=0
failed=0

for game in "$@"; do
  if [ ! -f "$game" ]; then
    echo "FAIL  not found: $game"
    total=$((total + 1))
    failed=$((failed + 1))
    continue
  fi
  for renderer in $RENDERERS; do
    total=$((total + 1))
    name="$(basename "$game") [$renderer]"
    out=$(mktemp)
    # A game that hangs the emulator itself never reports: stop it
    timeout -k 5 $((SECONDS_EACH * 2 + 60)) "$BIN" -i "$game" --renderer "$renderer" \
      --video auto --check "$SECONDS_EACH" > "$out" 2>&1
    code=$?
    { echo "=== $name (exit $code)"; cat "$out"; echo; } >> "$LOG"

    line=$(grep -a -o 'CHECK \(PASS\|FAIL\).*' "$out" | tail -n 1)
    if [ -z "$line" ]; then
      case $code in
        124|137) line="CHECK FAIL problem: hung, no answer in time" ;;
        *)       line="CHECK FAIL problem: stopped early, exit code $code" ;;
      esac
    elif [ "$renderer" = vulkan ] && ! grep -a -q 'Renderer: Vulkan' "$out"; then
      line="CHECK FAIL problem: Vulkan did not start. ${line#CHECK }"
    elif [ "$code" -ne 0 ] && [ "${line#CHECK PASS}" != "$line" ]; then
      line="CHECK FAIL problem: crashed on exit, code $code. ${line#CHECK }"
    fi
    case $line in "CHECK PASS"*) ;; *) failed=$((failed + 1)) ;; esac
    rm -f "$out"

    echo "${line#CHECK }  $name"
  done
done

echo
echo "$failed of $total checks failed. Full output: $LOG"
[ "$failed" -eq 0 ]
