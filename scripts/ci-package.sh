#!/bin/sh
# Package the built program for a release: dist/DOSINST-<tag>.zip holds the DOSINST folder
# as it is installed (DOSINST.EXE, DOSINST.CFG, README.md, LICENSE), and dist/DOSINST.EXE
# is the program alone, for updating an installed DOSINST.
#
#   scripts/ci-package.sh            the tag from Woodpecker (CI_COMMIT_TAG)
#   TAG=v1.2.3 scripts/ci-package.sh
#
# The tag has to match VERSION_STR in SOURCE/DOSINST.CPP, which the menu shows.
# DOSINST.EXE must already be built (scripts/ci-build.sh, the pipeline's test step).
set -eu

TAG="${TAG:-${CI_COMMIT_TAG:-}}"
DIST="${DIST:-dist}"

say() { echo "[ci-package] $*"; }
die() { echo "[ci-package] error: $*" >&2; exit 1; }

[ -n "$TAG" ] || die "cannot work out the tag — set TAG=v1.2.3"
[ -f DOSINST.EXE ] || die "DOSINST.EXE is not built — run scripts/ci-build.sh first"
SOURCE_VERSION="$(sed -n 's/^#define VERSION_STR *"\(.*\)".*/\1/p' SOURCE/DOSINST.CPP)"
[ "v$SOURCE_VERSION" = "$TAG" ] || die "the tag $TAG does not match VERSION_STR $SOURCE_VERSION in SOURCE/DOSINST.CPP"

rm -rf "$DIST"
mkdir -p "$DIST/DOSINST"
# DOSINST.CFG keeps its CRLF line ends: it is copied, not regenerated.
cp DOSINST.EXE DOSINST.CFG README.md LICENSE "$DIST/DOSINST/"
(cd "$DIST" && zip -q -r "DOSINST-$TAG.zip" DOSINST)
cp DOSINST.EXE "$DIST/"
rm -rf "$DIST/DOSINST"

say "built:"
ls -l "$DIST"
