#ifndef DOSINST_PLATFORM_DOS_SELF_UPDATER_H
#define DOSINST_PLATFORM_DOS_SELF_UPDATER_H

#include "../self_updater.h"

/* DOS does not lock the running executable: the install simply overwrites it. */
class DosSelfUpdater : public SelfUpdater {
public:
  bool completePending( int argc, char *argv[] );
  bool replaceLater( const char *from, const char *to );
  void finish();
};

#endif
