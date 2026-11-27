#!/bin/sh
# End-to-end test: serves test/repo over FTP on the host and runs WEDOS in a headless
# DOSBox Staging (NE2000 + mTCP) to list, install, update and remove programs.
#
#   PYTHON   python with pyftpdlib (default: python3)
#   DOSBOX   DOSBox Staging binary (default: the macOS app)
#   MTCP     folder with NE2000.COM and DHCP.EXE (default: net)
set -e
cd "$(dirname "$0")"
HERE=$(pwd)

PYTHON=${PYTHON:-python3}
../build.sh test > /dev/null
DOSBOX=${DOSBOX:-"/Applications/DOSBox Staging.app/Contents/MacOS/dosbox"}
MTCP=${MTCP:-$HERE/net}
PORT=${PORT:-2121}

WORK=$(mktemp -d)
trap 'kill $SERVER 2>/dev/null; rm -rf "$WORK"' EXIT

# The store is in APPS, as on the live server; WEDOS.CFG has no PATH, so the default.
mkdir -p "$WORK/ftp"
cp -R repo "$WORK/ftp/APPS"
ln -s ftp/APPS "$WORK/repo"
# HELLO is checked against a FILES.LST, BIGFILE only by the size the server reports.
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
# A Win32 program and the Win32 build of WEDOS: the DOS build lists neither.
mkdir -p "$WORK/repo/WINONLY" "$WORK/repo/WEDOSW"
printf '[program]\r\nname=Windows Only\r\nversion=1.0\r\nplatform=WIN32\r\n' > "$WORK/repo/WINONLY/INFO.INI"
printf '[program]\r\nname=WEDOSW\r\nversion=9.9.9\r\nplatform=WIN32\r\n' > "$WORK/repo/WEDOSW/INFO.INI"
mkdir -p "$WORK/c/WEDOS" "$WORK/c/MTCP"
cp ../../WEDOS.EXE "$WORK/c/WEDOS/"
cp ../build/WEDOS.EXE "$WORK/c/WEDOS/WEDOST.EXE"
cp "$MTCP/NE2000.COM" "$MTCP/DHCP.EXE" "$WORK/c/MTCP/"
printf 'PACKETINT 0x60\r\n' > "$WORK/c/MTCP/MTCP.CFG"
printf 'SERVER=10.0.2.2\r\nPORT=%s\r\nDEST=C:\\APPS\r\n' "$PORT" > "$WORK/c/WEDOS/WEDOS.CFG"

FTP_ROOT="$WORK/ftp" FTP_PORT=$PORT FTP_PASSIVE=60000-60099 "$PYTHON" ftpserver.py > "$WORK/ftp.log" 2>&1 &
SERVER=$!
sleep 1

# Runs the WEDOS command lines given as arguments, the output goes to $WORK/c/OUT.TXT.
# With MENUKEYS set, the test build runs the menu with those keys instead, and the
# screen it saved is turned into text in $WORK/out.txt.
run_dos() {
  {
    printf '[dosbox]\nmemsize = 16\n[cpu]\ncycles = max\n[ethernet]\nne2000 = on\n[autoexec]\n'
    printf 'mount c: "%s"\nc:\n' "$WORK/c"
    printf 'C:\\MTCP\\NE2000.COM 0x60 3 0x300 > NUL\nSET MTCPCFG=C:\\MTCP\\MTCP.CFG\nC:\\MTCP\\DHCP.EXE > NUL\n'
    printf 'ECHO.> C:\\OUT.TXT\n'
    if [ -n "$MENUKEYS" ]; then
      printf 'SET TESTKEYS=%s\nC:\\WEDOS\\WEDOST\n' "$MENUKEYS"
    fi
    for cmd in "$@"; do printf 'C:\\WEDOS\\WEDOS %s >> C:\\OUT.TXT\n' "$cmd"; done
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
check_not() {
  if grep -q -E "$1" "$WORK/out.txt"; then echo "FAIL  $2"; FAILED=1; else echo "ok    $2"; fi
}
check_file() {
  if cmp -s "$1" "$2"; then echo "ok    $3"; else echo "FAIL  $3"; FAILED=1; fi
}

echo "--- install"
run_dos "LIST" "INSTALL HELLO" "INSTALL bigfile" "LIST"
cat "$WORK/out.txt"
check '^HELLO +Hello World +1\.0 +- +new' "LIST shows HELLO as new"
check_not '^(WINONLY|WEDOSW) ' "LIST hides the Win32 programs"
check 'Installed Hello World 1\.0 to C:\\APPS\\HELLO' "INSTALL HELLO"
check 'Installed Big File Test 2\.1\.0' "INSTALL bigfile (lower case)"
check '^HELLO +Hello World +1\.0 +1\.0 +installed' "LIST shows HELLO as installed"
check_file "$WORK/c/APPS/HELLO/DATA/README.TXT" repo/HELLO/DATA/README.TXT "subfolder copied"
check_file "$WORK/c/APPS/HELLO/INFO.INI" repo/HELLO/INFO.INI "INFO.INI copied"
check_file "$WORK/c/APPS/BIGFILE/RANDOM.BIN" repo/BIGFILE/RANDOM.BIN "binary file is byte exact"
if grep -q 'DATA.README.TXT' "$WORK/c/APPS/HELLO/INSTALL.LST"; then echo "ok    INSTALL.LST lists the installed files"; else echo "FAIL  INSTALL.LST lists the installed files"; FAILED=1; fi
if [ ! -e "$WORK/c/APPS/HELLO/FILES.LST" ] && [ ! -e "$WORK/c/APPS/_DINEW" ]; then echo "ok    no FILES.LST copied, no temporary folder left"; else echo "FAIL  no FILES.LST copied, no temporary folder left"; FAILED=1; fi
printf '; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Hello World\r\nGENRE=Tool\r\nYEAR=2026\r\nDESCRIPTION=%s\r\n' \
  "$(sed -n 's/^description=//p' repo/HELLO/INFO.INI | tr -d '\r')" > "$WORK/metadata.ini"
check_file "$WORK/c/APPS/HELLO/METADATA.INI" "$WORK/metadata.ini" "METADATA.INI for GMENU written from INFO.INI"
printf '; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Big File Test\r\nDESCRIPTION=%s\r\n' \
  "$(sed -n 's/^description=//p' repo/BIGFILE/INFO.INI | tr -d '\r')" > "$WORK/metadata.ini"
check_file "$WORK/c/APPS/BIGFILE/METADATA.INI" "$WORK/metadata.ini" "METADATA.INI without genre and year"

echo "--- update and remove"
sed -i.bak -e 's/^version=1\.0/version=1.1/' -e 's/^genre=Tool/genre=Demo/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
printf 'New in 1.1\r\n' > "$WORK/repo/HELLO/NEW.TXT"
rm -rf "$WORK/repo/HELLO/DATA"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
printf 'my save\r\n' > "$WORK/c/APPS/HELLO/SAVE.DAT"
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
if [ ! -e "$WORK/c/APPS/HELLO/DATA" ]; then echo "ok    update deleted the files the new version has not"; else echo "FAIL  update deleted the files the new version has not"; FAILED=1; fi
if [ -e "$WORK/c/APPS/HELLO/SAVE.DAT" ]; then echo "ok    update kept the user's own file"; else echo "FAIL  update kept the user's own file"; FAILED=1; fi
if grep -q '^GENRE=Demo' "$WORK/c/APPS/HELLO/METADATA.INI"; then echo "ok    update rewrote WEDOS's METADATA.INI"; else echo "FAIL  update rewrote WEDOS's METADATA.INI"; FAILED=1; fi
if grep -q -i 'METADATA' "$WORK/c/APPS/HELLO/INSTALL.LST"; then echo "FAIL  METADATA.INI is not in INSTALL.LST"; FAILED=1; else echo "ok    METADATA.INI is not in INSTALL.LST"; fi

echo "--- bad download"
cp "$WORK/c/APPS/HELLO/HELLO.BAT" "$WORK/hello.bat.before"
sed -i.bak 's/^version=1\.1/version=1.2/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
printf '@echo off\r\necho Hello from WEDOS, changed after FILES.LST was written\r\n' > "$WORK/repo/HELLO/HELLO.BAT"
run_dos "INSTALL HELLO" "LIST"
cat "$WORK/out.txt"
check 'Error: HELLO.HELLO\.BAT: (bad checksum|got [0-9]+ bytes)' "a file that does not match FILES.LST stops the install"
check '^HELLO +Hello World +1\.2 +1\.1 +UPDATE' "the installed version stays 1.1"
check_file "$WORK/c/APPS/HELLO/HELLO.BAT" "$WORK/hello.bat.before" "the installed files are untouched"
if [ ! -e "$WORK/c/APPS/_DINEW" ]; then echo "ok    the temporary folder is removed"; else echo "FAIL  the temporary folder is removed"; FAILED=1; fi
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"

echo "--- self update"
mkdir -p "$WORK/repo/WEDOS"
cp ../../WEDOS.EXE "$WORK/repo/WEDOS/"
# A marker at the end, so the replaced executable can be told from the old one.
printf 'SELFTEST' >> "$WORK/repo/WEDOS/WEDOS.EXE"
printf '[program]\r\nname=WEDOS\r\ndescription=Self update test\r\nversion=9.9.9\r\n' > "$WORK/repo/WEDOS/INFO.INI"
printf 'Only in 9.9.9\r\n' > "$WORK/repo/WEDOS/NOTE.TXT"
printf 'SERVER=example.invalid\r\n' > "$WORK/repo/WEDOS/WEDOS.CFG"
sh ../../server/mkfiles.sh "$WORK/repo/WEDOS"
cp "$WORK/c/WEDOS/WEDOS.CFG" "$WORK/wedos.cfg.before"
VERSION=$(sed -n 's/^static const char Version\[\] = "\(.*\)";/\1/p' ../app/version.h)
run_dos "LIST" "INSTALL WEDOS" "LIST" "REMOVE WEDOS"
cat "$WORK/out.txt"
check "^WEDOS +WEDOS +9\.9\.9 +$VERSION +UPDATE" "LIST offers the update of WEDOS itself"
check 'Installed WEDOS 9\.9\.9 to C:\\WEDOS$' "WEDOS installs into its own folder"
check '^WEDOS +WEDOS +9\.9\.9 +9\.9\.9 +installed' "LIST shows WEDOS up to date"
check 'Error: WEDOS does not remove itself' "WEDOS cannot remove itself"
check_file "$WORK/c/WEDOS/NOTE.TXT" "$WORK/repo/WEDOS/NOTE.TXT" "the new files of WEDOS arrived"
check_file "$WORK/c/WEDOS/WEDOS.CFG" "$WORK/wedos.cfg.before" "WEDOS.CFG is kept"
check_file "$WORK/c/WEDOS/WEDOS.EXE" "$WORK/repo/WEDOS/WEDOS.EXE" "the running WEDOS.EXE was replaced"
if [ ! -e "$WORK/c/APPS/WEDOS" ]; then echo "ok    nothing went to C:\\APPS\\WEDOS"; else echo "FAIL  nothing went to C:\\APPS\\WEDOS"; FAILED=1; fi
if [ ! -e "$WORK/c/WEDOS/METADATA.INI" ]; then echo "ok    no METADATA.INI beside WEDOS itself"; else echo "FAIL  no METADATA.INI beside WEDOS itself"; FAILED=1; fi
rm -rf "$WORK/repo/WEDOS"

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
