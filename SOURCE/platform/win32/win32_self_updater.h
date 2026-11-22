/*
   WEDOSW.EXE cannot be overwritten while it runs. The update moves the new executable
   in as WEDOSW.NEW; when WEDOSW exits, WEDOSW.NEW is started with /REPLACE, waits
   until the old process has gone, and copies itself over WEDOSW.EXE. The next start
   deletes the WEDOSW.NEW that is left.
*/

#ifndef WEDOS_PLATFORM_WIN32_SELF_UPDATER_H
#define WEDOS_PLATFORM_WIN32_SELF_UPDATER_H

#include <windows.h>

#include "../self_updater.h"

class Win32SelfUpdater : public SelfUpdater {
public:
  Win32SelfUpdater();
  bool completePending( int argc, char *argv[] );
  bool replaceLater( const char *from, const char *to );
  void finish();

private:
  char pendingNew_[MAX_PATH];
  char pendingTarget_[MAX_PATH];
};

#endif
