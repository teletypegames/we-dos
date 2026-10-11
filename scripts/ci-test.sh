#!/bin/sh
# Run the end-to-end tests: an FTP server on the host, DOSINST.EXE in a headless DOSBox
# Staging (SOURCE/test/run.sh) and DOSINSTW.EXE under Wine (SOURCE/test/runw32.sh),
# listing, installing, updating and removing programs, and updating themselves.
set -eu
DOSBOX="${DOSBOX:-/opt/dosbox-staging/dosbox}" WATCOM="${WATCOM:-/opt/watcom}" PYTHON=python3 \
  sh SOURCE/test/run.sh
PYTHON=python3 sh SOURCE/test/runw32.sh
