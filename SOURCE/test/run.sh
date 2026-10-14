#!/bin/sh
# End-to-end test: serves test/repo over FTP on the host and runs DOSINST in a headless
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

# The store is in APPS, as on the live server; DOSINST.CFG has no PATH, so the default.
mkdir -p "$WORK/ftp"
cp -R repo "$WORK/ftp/APPS"
ln -s ftp/APPS "$WORK/repo"
# HELLO is checked against a FILES.LST, BIGFILE only by the size the server reports.
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
# A Win32 program and the Win32 build of DOSINST: the DOS build lists neither.
mkdir -p "$WORK/repo/WINONLY" "$WORK/repo/DOSINSTW"
printf '[program]\r\nname=Windows Only\r\nversion=1.0\r\nplatform=WIN32\r\n' > "$WORK/repo/WINONLY/INFO.INI"
printf '[program]\r\nname=DOSINSTW\r\nversion=9.9.9\r\nplatform=WIN32\r\n' > "$WORK/repo/DOSINSTW/INFO.INI"
mkdir -p "$WORK/c/DOSINST" "$WORK/c/MTCP"
cp ../../DOSINST.EXE "$WORK/c/DOSINST/"
cp ../build/DOSINST.EXE "$WORK/c/DOSINST/DOSINSTT.EXE"
cp "$MTCP/NE2000.COM" "$MTCP/DHCP.EXE" "$WORK/c/MTCP/"
printf 'PACKETINT 0x60\r\n' > "$WORK/c/MTCP/MTCP.CFG"
printf 'SERVER=10.0.2.2\r\nPORT=%s\r\nDEST=C:\\APPS\r\n' "$PORT" > "$WORK/c/DOSINST/DOSINST.CFG"

FTP_ROOT="$WORK/ftp" FTP_PORT=$PORT FTP_PASSIVE=60000-60099 "$PYTHON" ftpserver.py > "$WORK/ftp.log" 2>&1 &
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
check_not '^(WINONLY|DOSINSTW) ' "LIST hides the Win32 programs"
check 'Installed Hello World 1\.0 to C:\\APPS\\HELLO' "INSTALL HELLO"
check 'Installed Big File Test 2\.1\.0' "INSTALL bigfile (lower case)"
check '^HELLO +Hello World +1\.0 +1\.0 +installed' "LIST shows HELLO as installed"
check_file "$WORK/c/APPS/HELLO/DATA/README.TXT" repo/HELLO/DATA/README.TXT "subfolder copied"
check_file "$WORK/c/APPS/HELLO/INFO.INI" repo/HELLO/INFO.INI "INFO.INI copied"
check_file "$WORK/c/APPS/BIGFILE/RANDOM.BIN" repo/BIGFILE/RANDOM.BIN "binary file is byte exact"
if grep -q 'DATA.README.TXT' "$WORK/c/APPS/HELLO/INSTALL.LST"; then echo "ok    INSTALL.LST lists the installed files"; else echo "FAIL  INSTALL.LST lists the installed files"; FAILED=1; fi
if [ ! -e "$WORK/c/APPS/HELLO/FILES.LST" ] && [ ! -e "$WORK/c/APPS/_DINEW" ]; then echo "ok    no FILES.LST copied, no temporary folder left"; else echo "FAIL  no FILES.LST copied, no temporary folder left"; FAILED=1; fi

echo "--- update and remove"
sed -i.bak 's/^version=1\.0/version=1.1/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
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

echo "--- bad download"
cp "$WORK/c/APPS/HELLO/HELLO.BAT" "$WORK/hello.bat.before"
sed -i.bak 's/^version=1\.1/version=1.2/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
printf '@echo off\r\necho Hello from DOSINST, changed after FILES.LST was written\r\n' > "$WORK/repo/HELLO/HELLO.BAT"
run_dos "INSTALL HELLO" "LIST"
cat "$WORK/out.txt"
check 'Error: HELLO.HELLO\.BAT: (bad checksum|got [0-9]+ bytes)' "a file that does not match FILES.LST stops the install"
check '^HELLO +Hello World +1\.2 +1\.1 +UPDATE' "the installed version stays 1.1"
check_file "$WORK/c/APPS/HELLO/HELLO.BAT" "$WORK/hello.bat.before" "the installed files are untouched"
if [ ! -e "$WORK/c/APPS/_DINEW" ]; then echo "ok    the temporary folder is removed"; else echo "FAIL  the temporary folder is removed"; FAILED=1; fi
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"

echo "--- self update"
mkdir -p "$WORK/repo/DOSINST"
cp ../../DOSINST.EXE "$WORK/repo/DOSINST/"
# A marker at the end, so the replaced executable can be told from the old one.
printf 'SELFTEST' >> "$WORK/repo/DOSINST/DOSINST.EXE"
printf '[program]\r\nname=DOSINST\r\ndescription=Self update test\r\nversion=9.9.9\r\n' > "$WORK/repo/DOSINST/INFO.INI"
printf 'Only in 9.9.9\r\n' > "$WORK/repo/DOSINST/NOTE.TXT"
printf 'SERVER=example.invalid\r\n' > "$WORK/repo/DOSINST/DOSINST.CFG"
sh ../../server/mkfiles.sh "$WORK/repo/DOSINST"
cp "$WORK/c/DOSINST/DOSINST.CFG" "$WORK/dosinst.cfg.before"
VERSION=$(sed -n 's/^static const char Version\[\] = "\(.*\)";/\1/p' ../app/version.h)
run_dos "LIST" "INSTALL DOSINST" "LIST" "REMOVE DOSINST"
cat "$WORK/out.txt"
check "^DOSINST +DOSINST +9\.9\.9 +$VERSION +UPDATE" "LIST offers the update of DOSINST itself"
check 'Installed DOSINST 9\.9\.9 to C:\\DOSINST$' "DOSINST installs into its own folder"
check '^DOSINST +DOSINST +9\.9\.9 +9\.9\.9 +installed' "LIST shows DOSINST up to date"
check 'Error: DOSINST does not remove itself' "DOSINST cannot remove itself"
check_file "$WORK/c/DOSINST/NOTE.TXT" "$WORK/repo/DOSINST/NOTE.TXT" "the new files of DOSINST arrived"
check_file "$WORK/c/DOSINST/DOSINST.CFG" "$WORK/dosinst.cfg.before" "DOSINST.CFG is kept"
check_file "$WORK/c/DOSINST/DOSINST.EXE" "$WORK/repo/DOSINST/DOSINST.EXE" "the running DOSINST.EXE was replaced"
if [ ! -e "$WORK/c/APPS/DOSINST" ]; then echo "ok    nothing went to C:\\APPS\\DOSINST"; else echo "FAIL  nothing went to C:\\APPS\\DOSINST"; FAILED=1; fi
rm -rf "$WORK/repo/DOSINST"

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
