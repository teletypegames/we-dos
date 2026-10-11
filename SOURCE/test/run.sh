#!/bin/sh
# End-to-end test: serves test/repo over FTP on the host and runs DOSINST in a headless
# DOSBox Staging (NE2000 + mTCP) to list, install, update and remove programs.
#
#   PYTHON   python with pyftpdlib (default: python3)
#   DOSBOX   DOSBox Staging binary (default: the macOS app)
#   MTCP     folder with NE2000.COM and DHCP.EXE (default: ../../../MTCP)
set -e
cd "$(dirname "$0")"
HERE=$(pwd)

PYTHON=${PYTHON:-python3}
../build.sh test > /dev/null
DOSBOX=${DOSBOX:-"/Applications/DOSBox Staging.app/Contents/MacOS/dosbox"}
MTCP=${MTCP:-$HERE/../../../MTCP}
PORT=${PORT:-2121}

WORK=$(mktemp -d)
trap 'kill $SERVER 2>/dev/null; rm -rf "$WORK"' EXIT

cp -R repo "$WORK/repo"
mkdir -p "$WORK/c/DOSINST" "$WORK/c/MTCP"
cp ../../DOSINST.EXE "$WORK/c/DOSINST/"
cp ../build/DOSINST.EXE "$WORK/c/DOSINST/DOSINSTT.EXE"
cp "$MTCP/NE2000.COM" "$MTCP/DHCP.EXE" "$WORK/c/MTCP/"
printf 'PACKETINT 0x60\r\n' > "$WORK/c/MTCP/MTCP.CFG"
printf 'SERVER=10.0.2.2\r\nPORT=%s\r\nDEST=C:\\APPS\r\n' "$PORT" > "$WORK/c/DOSINST/DOSINST.CFG"

FTP_ROOT="$WORK/repo" FTP_PORT=$PORT FTP_PASSIVE=60000-60099 "$PYTHON" ../../server/ftpserver.py > "$WORK/ftp.log" 2>&1 &
SERVER=$!
sleep 1

# Runs the DOSINST command lines given as arguments, the output goes to $WORK/c/OUT.TXT.
# With MENUKEYS set, the test build runs the menu with those keys instead, and the
# screen it saved is turned into text in $WORK/out.txt.
run_dos() {
  {
    printf '[dosbox]\nmemsize = 16\n[cpu]\ncycles = max\n[ethernet]\nne2000 = on\n[autoexec]\n'
    printf 'mount c: "%s"\nc:\n' "$WORK/c"
    printf 'C:\\MTCP\\NE2000.COM 0x60 3 0x300 > NUL\nSET MTCPCFG=C:\\MTCP\\MTCP.CFG\nC:\\MTCP\\DHCP.EXE > NUL\n'
    printf 'ECHO.> C:\\OUT.TXT\n'
    if [ -n "$MENUKEYS" ]; then
      printf 'SET TESTKEYS=%s\nC:\\DOSINST\\DOSINSTT\n' "$MENUKEYS"
    fi
    for cmd in "$@"; do printf 'C:\\DOSINST\\DOSINST %s >> C:\\OUT.TXT\n' "$cmd"; done
    printf 'exit\n'
  } > "$WORK/test.conf"
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy perl -e 'alarm 180; exec @ARGV' \
    "$DOSBOX" --noprimaryconf --nolocalconf -conf "$WORK/test.conf" > "$WORK/dosbox.log" 2>&1
  if [ -n "$MENUKEYS" ]; then
    "$PYTHON" -c 'import sys; d = open(sys.argv[1], "rb").read()
for y in range(25): print("".join(chr(c) if 32 <= c < 127 else " " for c in d[y * 160:y * 160 + 160:2]).rstrip())' \
      "$WORK/c/SCREEN.BIN" > "$WORK/out.txt"
  else
    tr -d '\r' < "$WORK/c/OUT.TXT" | grep -v -E '^(Resolving|Connecting|Reading) |^$' > "$WORK/out.txt" || true
  fi
}

FAILED=0
check() {
  if grep -q -E "$1" "$WORK/out.txt"; then echo "ok    $2"; else echo "FAIL  $2"; FAILED=1; fi
}
check_file() {
  if cmp -s "$1" "$2"; then echo "ok    $3"; else echo "FAIL  $3"; FAILED=1; fi
}

echo "--- install"
run_dos "LIST" "INSTALL HELLO" "INSTALL bigfile" "LIST"
cat "$WORK/out.txt"
check '^HELLO +Hello World +1\.0 +- +new' "LIST shows HELLO as new"
check 'Installed Hello World 1\.0 to C:\\APPS\\HELLO' "INSTALL HELLO"
check 'Installed Big File Test 2\.1\.0' "INSTALL bigfile (lower case)"
check '^HELLO +Hello World +1\.0 +1\.0 +installed' "LIST shows HELLO as installed"
check_file "$WORK/c/APPS/HELLO/DATA/README.TXT" repo/HELLO/DATA/README.TXT "subfolder copied"
check_file "$WORK/c/APPS/HELLO/INFO.INI" repo/HELLO/INFO.INI "INFO.INI copied"
check_file "$WORK/c/APPS/BIGFILE/RANDOM.BIN" repo/BIGFILE/RANDOM.BIN "binary file is byte exact"

echo "--- update and remove"
sed -i.bak 's/^version=1\.0/version=1.1/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
printf 'New in 1.1\r\n' > "$WORK/repo/HELLO/NEW.TXT"
run_dos "LIST" "INSTALL HELLO" "REMOVE BIGFILE" "REMOVE NOTHERE" "LIST"
cat "$WORK/out.txt"
check '^HELLO +Hello World +1\.1 +1\.0 +UPDATE' "LIST shows the update"
check 'Installed Hello World 1\.1' "INSTALL HELLO updates"
check '^HELLO +Hello World +1\.1 +1\.1 +installed' "LIST shows HELLO up to date"
check_file "$WORK/c/APPS/HELLO/NEW.TXT" "$WORK/repo/HELLO/NEW.TXT" "new file arrived with the update"
check 'Removed C:\\APPS\\BIGFILE' "REMOVE BIGFILE"
check 'Error: NOTHERE is not installed' "REMOVE of a missing program fails"
check '^BIGFILE +Big File Test +2\.1\.0 +- +new' "LIST shows BIGFILE as new again"
if [ -e "$WORK/c/APPS/BIGFILE" ]; then echo "FAIL  BIGFILE folder deleted"; FAILED=1; else echo "ok    BIGFILE folder deleted"; fi

echo "--- local only"
rm -rf "$WORK/repo/HELLO"
run_dos "LIST"
cat "$WORK/out.txt"
check '^HELLO +Hello World +- +1\.1 +local only' "program gone from the server is listed as local only"

echo "--- menu"
MENUKEYS="5000 5300 0079" run_dos
cat "$WORK/out.txt"
check 'Removed HELLO' "Del + Y in the menu removes the selected program"
check '^ Big File Test +BIGFILE +2\.1\.0 +- +new$' "menu shows the program list"
if [ -e "$WORK/c/APPS/HELLO" ]; then echo "FAIL  HELLO folder deleted"; FAILED=1; else echo "ok    HELLO folder deleted"; fi
MENUKEYS="1C0D" run_dos
check 'Installed Big File Test 2\.1\.0' "Enter in the menu installs the selected program"
check '^ Big File Test +BIGFILE +2\.1\.0 +2\.1\.0 +installed$' "menu shows it as installed"
check_file "$WORK/c/APPS/BIGFILE/RANDOM.BIN" repo/BIGFILE/RANDOM.BIN "menu install is byte exact"

[ $FAILED = 0 ] && echo "All tests passed." || { echo "Some tests FAILED."; exit 1; }
