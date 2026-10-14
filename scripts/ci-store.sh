#!/bin/sh
# Publish the built programs to the DOSINST program store
# (ftp://ftp.teletypegames.org/APPS), so DOSINST can update itself: the DOSINST folder
# (DOSINST.EXE, PLATFORM=DOS) and the
# DOSINSTW folder (DOSINSTW.EXE, PLATFORM=WIN32), each with README.md, LICENSE, an
# INFO.INI that has the version of the tag, and FILES.LST (server/mkfiles.sh) that DOSINST
# checks the downloads against. Each build installs its own folder into its own folder and
# does not list the other one. DOSINST.CFG is left out: an update never touches the
# settings of an installed DOSINST.
#
#   scripts/ci-store.sh              the tag from Woodpecker (CI_COMMIT_TAG)
#   TAG=v1.2.3 STORE=/tmp/store scripts/ci-store.sh
#
# STORE is the store's programs folder; in the pipeline /srv/stacks/ftp-server/root/APPS of
# the server is mounted there. Each new folder is put together next to the old one and
# swapped in with two renames, so a download never sees it half written. The files get
# STORE_OWNER (the server's tasi user), so the store can be managed without sudo.
set -eu

TAG="${TAG:-${CI_COMMIT_TAG:-}}"
STORE="${STORE:-/store}"
STORE_OWNER="${STORE_OWNER:-1000:1000}"

say() { echo "[ci-store] $*"; }
die() { echo "[ci-store] error: $*" >&2; exit 1; }

[ -n "$TAG" ] || die "cannot work out the tag — set TAG=v1.2.3"
[ -d "$STORE" ] || die "no store folder at $STORE"
VERSION="${TAG#v}"

# publish FOLDER NAME PLATFORM DESCRIPTION
publish() {
  name="$1"
  [ -f "$name.EXE" ] || die "$name.EXE is not built — run scripts/ci-build.sh first"
  new="$STORE/.$name.new"
  old="$STORE/.$name.old"
  rm -rf "$new" "$old"
  mkdir "$new"
  cp "$name.EXE" README.md LICENSE "$new/"
  printf '[program]\r\nname=%s\r\ndescription=%s\r\nversion=%s\r\nplatform=%s\r\n' \
    "$2" "$4" "$VERSION" "$3" > "$new/INFO.INI"
  sh server/mkfiles.sh "$new"
  chown -R "$STORE_OWNER" "$new" 2>/dev/null || say "could not chown to $STORE_OWNER, keeping the owner"
  chmod -R a+rX "$new"
  if [ -d "$STORE/$name" ]; then
    mv "$STORE/$name" "$old"
  fi
  mv "$new" "$STORE/$name"
  rm -rf "$old"
  say "published $name $VERSION:"
  ls -l "$STORE/$name"
}

publish DOSINST "DOSInst Store" DOS "Installs, updates and removes DOS programs from this store. Installing it here updates DOSINST itself, in its own folder; DOSINST.CFG is kept."
publish DOSINSTW "DOSInst Store for Windows" WIN32 "DOSINST for Windows 95 and later. Installing it here updates DOSINSTW itself, in its own folder; DOSINST.CFG is kept."
