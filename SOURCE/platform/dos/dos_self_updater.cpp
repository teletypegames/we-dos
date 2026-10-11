#include "dos_self_updater.h"

bool DosSelfUpdater::completePending( int, char *[] ) {
  return false;
}

bool DosSelfUpdater::replaceLater( const char *, const char * ) {
  return false;
}

void DosSelfUpdater::finish() {}
