#!/bin/sh
# End-to-end test of the Win32 build (WEDOSW.EXE) under Wine: serves test/repo over FTP
# on the host and runs WEDOSW from the command line to list, install, update and remove
# programs, and to update itself from the store's WEDOSW folder.
#
#   PYTHON   python with pyftpdlib (default: python3)
#   WINE     wine binary (default: wine)
set -e
cd "$(dirname "$0")"

PYTHON=${PYTHON:-python3}
WINE=${WINE:-wine}
PORT=${PORT:-2122}
export WINEDEBUG=-all WINEPREFIX="${WINEPREFIX:-/tmp/wedos-wine}"

WORK=$(mktemp -d)
trap 'kill $SERVER 2>/dev/null; rm -rf "$WORK"' EXIT
# Wine maps / to Z:, so Z:\... is the same folder seen from Windows.
WINWORK="Z:$(echo "$WORK" | tr '/' '\\')"

# The store is in APPS, as on the live server; WEDOS.CFG has no PATH, so the default.
mkdir -p "$WORK/ftp"
cp -R repo "$WORK/ftp/APPS"
ln -s ftp/APPS "$WORK/repo"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
mkdir -p "$WORK/repo/WINONLY" "$WORK/repo/WEDOS"
printf '[program]\r\nname=Windows Only\r\nversion=1.0\r\nplatform=WIN32\r\n' > "$WORK/repo/WINONLY/INFO.INI"
printf '[program]\r\nname=WEDOS\r\nversion=9.9.9\r\nplatform=DOS\r\n' > "$WORK/repo/WEDOS/INFO.INI"

mkdir -p "$WORK/bin"
cp ../../WEDOSW.EXE "$WORK/bin/"
printf 'SERVER=127.0.0.1\r\nPORT=%s\r\nDEST=%s\\APPS\r\n' "$PORT" "$WINWORK" > "$WORK/bin/WEDOS.CFG"

FTP_ROOT="$WORK/ftp" FTP_PORT=$PORT FTP_PASSIVE=60100-60199 "$PYTHON" ftpserver.py > "$WORK/ftp.log" 2>&1 &
SERVER=$!
sleep 1

run_w32() {
  : > "$WORK/out.txt"
  for cmd in "$@"; do
    # shellcheck disable=SC2086
    "$WINE" "$WORK/bin/WEDOSW.EXE" $cmd 2>/dev/null | tr -d '\r' |
      grep -v -E '^(Resolving|Connecting|Reading|Installing) ' >> "$WORK/out.txt" || true
  done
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
run_w32 "LIST" "INSTALL HELLO" "INSTALL BIGFILE" "LIST"
cat "$WORK/out.txt"
check '^HELLO +Hello World +1\.0 +- +new' "LIST shows HELLO"
check '^WINONLY +Windows Only +1\.0 +- +new' "LIST shows the Win32 program"
check_not '^WEDOS ' "LIST hides the DOS build of WEDOS"
check 'Installed Hello World 1\.0 to Z:.*\\APPS\\HELLO' "INSTALL HELLO (checked against FILES.LST)"
check 'Installed Big File Test 2\.1\.0' "INSTALL BIGFILE (checked by size)"
check_file "$WORK/APPS/HELLO/DATA/README.TXT" repo/HELLO/DATA/README.TXT "subfolder copied"
check_file "$WORK/APPS/BIGFILE/RANDOM.BIN" repo/BIGFILE/RANDOM.BIN "binary file is byte exact"
check '^HELLO +Hello World +1\.0 +1\.0 +installed' "LIST shows HELLO as installed"

echo "--- update, bad download, remove"
sed -i.bak 's/^version=1\.0/version=1.1/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
rm -rf "$WORK/repo/HELLO/DATA"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
printf 'my save\r\n' > "$WORK/APPS/HELLO/SAVE.DAT"
run_w32 "INSTALL HELLO"
check 'Installed Hello World 1\.1' "INSTALL HELLO updates"
if [ ! -e "$WORK/APPS/HELLO/DATA" ] && [ -e "$WORK/APPS/HELLO/SAVE.DAT" ]; then
  echo "ok    update deleted the old files and kept the user's file"
else
  echo "FAIL  update deleted the old files and kept the user's file"; FAILED=1
fi
sed -i.bak 's/^version=1\.1/version=1.2/' "$WORK/repo/HELLO/INFO.INI" && rm "$WORK/repo/HELLO/INFO.INI.bak"
sh ../../server/mkfiles.sh "$WORK/repo/HELLO"
printf 'changed after FILES.LST was written\r\n' > "$WORK/repo/HELLO/HELLO.BAT"
run_w32 "INSTALL HELLO" "LIST" "REMOVE BIGFILE"
cat "$WORK/out.txt"
check 'Error: HELLO.HELLO\.BAT: (bad checksum|got [0-9]+ bytes)' "a file that does not match FILES.LST stops the install"
check '^HELLO +Hello World +1\.2 +1\.1 +UPDATE' "the installed version stays 1.1"
check 'Removed Z:.*\\APPS\\BIGFILE' "REMOVE BIGFILE"
[ ! -e "$WORK/APPS/BIGFILE" ] && echo "ok    BIGFILE folder deleted" || { echo "FAIL  BIGFILE folder deleted"; FAILED=1; }

echo "--- self update"
mkdir -p "$WORK/repo/WEDOSW"
cp ../../WEDOSW.EXE "$WORK/repo/WEDOSW/"
# A marker at the end, so the replaced executable can be told from the old one.
printf 'SELFTEST' >> "$WORK/repo/WEDOSW/WEDOSW.EXE"
printf '[program]\r\nname=WEDOSW\r\nversion=9.9.9\r\nplatform=WIN32\r\n' > "$WORK/repo/WEDOSW/INFO.INI"
printf 'Only in 9.9.9\r\n' > "$WORK/repo/WEDOSW/NOTE.TXT"
printf 'SERVER=example.invalid\r\n' > "$WORK/repo/WEDOSW/WEDOS.CFG"
sh ../../server/mkfiles.sh "$WORK/repo/WEDOSW"
cp "$WORK/bin/WEDOS.CFG" "$WORK/cfg.before"
VERSION=$(sed -n 's/^static const char Version\[\] = "\(.*\)";/\1/p' ../app/version.h)
run_w32 "LIST" "INSTALL WEDOSW" "LIST" "REMOVE WEDOSW"
cat "$WORK/out.txt"
check "^WEDOSW +WEDOSW +9\.9\.9 +$VERSION +UPDATE" "LIST offers the update of WEDOSW itself"
check 'Installed WEDOSW 9\.9\.9 to Z:.*\\bin$' "WEDOSW installs into its own folder"
check '^WEDOSW +WEDOSW +9\.9\.9 +9\.9\.9 +installed' "LIST shows WEDOSW up to date"
check 'Error: WEDOS does not remove itself' "WEDOSW cannot remove itself"
check_file "$WORK/bin/NOTE.TXT" "$WORK/repo/WEDOSW/NOTE.TXT" "the new files of WEDOSW arrived"
check_file "$WORK/bin/WEDOS.CFG" "$WORK/cfg.before" "WEDOS.CFG is kept"
# The running WEDOSW.EXE is replaced only after WEDOSW exits, by WEDOSW.NEW /REPLACE.
for i in $(seq 1 60); do
  cmp -s "$WORK/bin/WEDOSW.EXE" "$WORK/repo/WEDOSW/WEDOSW.EXE" && break
  sleep 1
done
check_file "$WORK/bin/WEDOSW.EXE" "$WORK/repo/WEDOSW/WEDOSW.EXE" "the running WEDOSW.EXE was replaced after it exited"
sleep 2
run_w32 "LIST"
check '^WEDOSW +WEDOSW +9\.9\.9 +9\.9\.9 +installed' "the new WEDOSW.EXE runs"
[ ! -e "$WORK/bin/WEDOSW.NEW" ] && echo "ok    the next start deletes WEDOSW.NEW" || { echo "FAIL  the next start deletes WEDOSW.NEW"; FAILED=1; }

[ $FAILED = 0 ] && echo "All Win32 tests passed." || { echo "Some Win32 tests FAILED."; exit 1; }
