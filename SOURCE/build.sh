#!/bin/sh
# Builds ../DOSINST.EXE with Open Watcom v2 (https://github.com/open-watcom/open-watcom-v2).
# WATCOM points to the Open Watcom folder (default: ~/.local/opt/watcom).
# ./build.sh test builds the test version (scripted keys, see test/run.sh) to build/DOSINST.EXE.
set -e
cd "$(dirname "$0")"

WATCOM=${WATCOM:-$HOME/.local/opt/watcom}
case "$(uname -s)-$(uname -m)" in
  Darwin-arm64) BIN=armo64 ;;
  Darwin-*) BIN=bino64 ;;
  Linux-aarch64) BIN=arml64 ;;
  *) BIN=binl64 ;;
esac
export WATCOM INCLUDE="$WATCOM/h" PATH="$WATCOM/$BIN:$PATH"

OBJ=build
OUT=../DOSINST.EXE
DEFS=
if [ "$1" = test ]; then
  OUT=$OBJ/DOSINST.EXE
  DEFS=-dTEST
fi
rm -rf "$OBJ"
mkdir -p "$OBJ"

OPTS="-0 -ml -oh -ok -os -s -ei -zp2 -zpw -we -zq -i=MTCP/TCPINC -i=."
for f in PACKET ARP ETH IP TCP TCPSOCKM UDP UTILS DNS TIMER TRACE; do
  wpp MTCP/TCPLIB/$f.CPP $OPTS '-dCFG_H="stack.cfg"' -fo="$OBJ/$f.obj"
done
wasm -0 -ml -zq MTCP/TCPLIB/IPASM.ASM -fo="$OBJ/IPASM.obj"
wpp DOSINST.CPP $OPTS $DEFS '-dCFG_H="stack.cfg"' -fo="$OBJ/DOSINST.obj"

FILES=$(cd "$OBJ" && ls *.obj | sed "s|^|$OBJ/|" | paste -sd, -)
wlink system dos option quiet option eliminate option stack=8192 name "$OUT" file "$FILES"
rm -f "$OBJ"/*.obj
ls -l "$OUT"
