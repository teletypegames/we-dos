#!/bin/sh
# Builds ../DOSINST.EXE (DOS) and ../DOSINSTW.EXE (Win32) with Open Watcom v2
# (https://github.com/open-watcom/open-watcom-v2).
# WATCOM points to the Open Watcom folder (default: ~/.local/opt/watcom).
# ./build.sh test builds the test versions (scripted keys, see test/run.sh) into build/.
set -e
cd "$(dirname "$0")"

WATCOM=${WATCOM:-$HOME/.local/opt/watcom}
case "$(uname -s)-$(uname -m)" in
  Darwin-arm64) BIN=armo64 ;;
  Darwin-*) BIN=bino64 ;;
  Linux-aarch64) BIN=arml64 ;;
  *) BIN=binl64 ;;
esac
export WATCOM PATH="$WATCOM/$BIN:$PATH"

OBJ=build
OUT=../DOSINST.EXE
OUTW=../DOSINSTW.EXE
DEFS=
if [ "$1" = test ]; then
  OUT=$OBJ/DOSINST.EXE
  OUTW=$OBJ/DOSINSTW.EXE
  DEFS=-dTEST
fi
rm -rf "$OBJ"
mkdir -p "$OBJ"

# mTCP includes its headers in mixed case ("types.h", "Eth.h", "Global.Cfg") while the
# files are upper case. A case-sensitive file system (Linux) needs a link for every name
# the sources use; on macOS the links are harmless.
INC=$OBJ/inc
mkdir -p "$INC"
for name in $(cat MTCP/TCPLIB/*.CPP MTCP/TCPINC/* DOSINST.CPP PLATDOS.CPP STACK.CFG |
              sed -n 's/^ *# *include *"\([^"]*\)".*/\1/p' | sort -u) stack.cfg; do
  file=$(find MTCP/TCPINC . -maxdepth 1 -type f -iname "$name" | head -1)
  [ -n "$file" ] && ln -sf "$(pwd)/$file" "$INC/$name"
done

DOS="-0 -ml -oh -ok -os -s -ei -zp2 -zpw -we -zq -i=$INC -i=MTCP/TCPINC -i=. -i=$WATCOM/h"
for f in PACKET ARP ETH IP TCP TCPSOCKM UDP UTILS DNS TIMER TRACE; do
  wpp MTCP/TCPLIB/$f.CPP $DOS '-dCFG_H="stack.cfg"' -fo="$OBJ/$f.obj"
done
wasm -0 -ml -zq MTCP/TCPLIB/IPASM.ASM -fo="$OBJ/IPASM.obj"
wpp PLATDOS.CPP $DOS '-dCFG_H="stack.cfg"' -fo="$OBJ/PLATDOS.obj"
wpp DOSINST.CPP $DOS $DEFS -fo="$OBJ/DOSINST.obj"
FILES=$(cd "$OBJ" && ls *.obj | sed "s|^|$OBJ/|" | paste -sd, -)
wlink system dos option quiet option eliminate option stack=8192 name "$OUT" file "$FILES"
rm -f "$OBJ"/*.obj

# Win32: the same DOSINST.CPP with PLATW32.CPP, a console program for Windows 95 and later.
W32="-bt=nt -3r -mf -oh -ok -os -s -ei -zp4 -we -zq -i=. -i=$WATCOM/h -i=$WATCOM/h/nt"
wpp386 PLATW32.CPP $W32 -fo="$OBJ/PLATW32.obj"
wpp386 DOSINST.CPP $W32 $DEFS -fo="$OBJ/DOSINSTW.obj"
wlink system nt option quiet option eliminate name "$OUTW" file "$OBJ/DOSINSTW.obj,$OBJ/PLATW32.obj" library wsock32
rm -rf "$OBJ"/*.obj "$INC"
ls -l "$OUT" "$OUTW"
