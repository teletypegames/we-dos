#!/bin/sh
# Write FOLDER/FILES.LST for DOSINST: one line per file, "crc32 size path" (CRC32 as in
# zip/gzip, in hex; the path relative to FOLDER with '/'). DOSINST checks every download
# against it. Run it whenever the folder changes:
#
#   server/mkfiles.sh programs/GMENU
#
# The CRC comes from the gzip trailer, so it needs nothing beyond a POSIX shell and gzip.
set -eu

DIR="${1:?usage: mkfiles.sh FOLDER}"
cd "$DIR"
LIST=FILES.LST
TMP="$LIST.new"

find . -type f ! -name "$LIST" ! -name "$TMP" ! -name INSTALL.LST | sed 's|^\./||' | sort |
while IFS= read -r f; do
  crc=$(gzip -c "$f" | tail -c 8 | od -An -tx4 -N4 | tr -d ' \n')
  size=$(wc -c < "$f" | tr -d ' ')
  printf '%s %s %s\r\n' "$crc" "$size" "$f"
done > "$TMP"
mv "$TMP" "$LIST"
