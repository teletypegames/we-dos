#!/bin/sh
# Package the built programs for a release: dist/DOSINST-<tag>.zip holds the DOSINST folder
# as it is installed on DOS (DOSINST.EXE, DOSINST.CFG, README.md, LICENSE), and
# dist/DOSINSTW-<tag>.zip the DOSINSTW folder for Windows (DOSINSTW.EXE instead). The
# executables alone, dist/DOSINST.EXE and dist/DOSINSTW.EXE, update an installed one.
#
#   scripts/ci-package.sh            the tag from Woodpecker (CI_COMMIT_TAG)
#   TAG=v1.2.3 scripts/ci-package.sh
#
# The tag has to match VERSION_STR in SOURCE/DOSINST.CPP, which the menu shows.
# Both must already be built (scripts/ci-build.sh, the pipeline's test step).
set -eu

TAG="${TAG:-${CI_COMMIT_TAG:-}}"
DIST="${DIST:-dist}"

say() { echo "[ci-package] $*"; }
die() { echo "[ci-package] error: $*" >&2; exit 1; }

[ -n "$TAG" ] || die "cannot work out the tag — set TAG=v1.2.3"
for exe in DOSINST.EXE DOSINSTW.EXE; do
  [ -f "$exe" ] || die "$exe is not built — run scripts/ci-build.sh first"
done
SOURCE_VERSION="$(sed -n 's/^#define VERSION_STR *"\(.*\)".*/\1/p' SOURCE/DOSINST.CPP)"
[ "v$SOURCE_VERSION" = "$TAG" ] || die "the tag $TAG does not match VERSION_STR $SOURCE_VERSION in SOURCE/DOSINST.CPP"

rm -rf "$DIST"
mkdir -p "$DIST"
for name in DOSINST DOSINSTW; do
  mkdir "$DIST/$name"
  # DOSINST.CFG keeps its CRLF line ends: it is copied, not regenerated.
  cp "$name.EXE" DOSINST.CFG README.md LICENSE "$DIST/$name/"
  (cd "$DIST" && zip -q -r "$name-$TAG.zip" "$name")
  cp "$name.EXE" "$DIST/"
  rm -rf "${DIST:?}/$name"
done

say "built:"
ls -l "$DIST"
