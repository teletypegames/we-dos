#!/bin/sh
# Run the end-to-end tests (SOURCE/test/run.sh): an FTP server on the host, DOSINST in a
# headless DOSBox Staging, listing, installing, updating and removing programs.
set -eu
DOSBOX="${DOSBOX:-/opt/dosbox-staging/dosbox}" WATCOM="${WATCOM:-/opt/watcom}" PYTHON=python3 \
  sh SOURCE/test/run.sh
