#!/bin/sh
# Publish the built program to the DOSINST program store (ftp://ftp.teletypegames.org), so
# DOSINST can update itself: the DOSINST folder (DOSINST.EXE, README.md, LICENSE) with an
# INFO.INI that has the version of the tag, and FILES.LST (server/mkfiles.sh) that DOSINST
# checks the downloads against. DOSINST.CFG is left out: an update never touches the
# settings of an installed DOSINST.
#
#   scripts/ci-store.sh              the tag from Woodpecker (CI_COMMIT_TAG)
#   TAG=v1.2.3 STORE=/tmp/store scripts/ci-store.sh
#
# STORE is the store's programs folder; in the pipeline /srv/stacks/dosinst/programs of
# the server is mounted there. The new folder is put together next to the old one and
# swapped in with two renames, so a download never sees it half written. The files get
# STORE_OWNER (the server's tasi user), so the store can be managed without sudo.
set -eu

TAG="${TAG:-${CI_COMMIT_TAG:-}}"
STORE="${STORE:-/store}"
STORE_OWNER="${STORE_OWNER:-1000:1000}"
NAME=DOSINST

say() { echo "[ci-store] $*"; }
die() { echo "[ci-store] error: $*" >&2; exit 1; }

[ -n "$TAG" ] || die "cannot work out the tag — set TAG=v1.2.3"
[ -f DOSINST.EXE ] || die "DOSINST.EXE is not built — run scripts/ci-build.sh first"
[ -d "$STORE" ] || die "no store folder at $STORE"

VERSION="${TAG#v}"
NEW="$STORE/.$NAME.new"
OLD="$STORE/.$NAME.old"

rm -rf "$NEW" "$OLD"
mkdir "$NEW"
cp DOSINST.EXE README.md LICENSE "$NEW/"
printf '[program]\r\nname=DOSINST\r\ndescription=Installs, updates and removes DOS programs from this store. Installing it here updates DOSINST itself, in its own folder; DOSINST.CFG is kept.\r\nversion=%s\r\n' \
  "$VERSION" > "$NEW/INFO.INI"
sh server/mkfiles.sh "$NEW"
chown -R "$STORE_OWNER" "$NEW" 2>/dev/null || say "could not chown to $STORE_OWNER, keeping the owner"
chmod -R a+rX "$NEW"

if [ -d "$STORE/$NAME" ]; then
  mv "$STORE/$NAME" "$OLD"
fi
mv "$NEW" "$STORE/$NAME"
rm -rf "$OLD"

say "published $NAME $VERSION:"
ls -l "$STORE/$NAME"
