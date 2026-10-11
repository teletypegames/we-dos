/*
   DOSINSTW.EXE cannot be overwritten while it runs. The update moves the new executable
   in as DOSINSTW.NEW; when DOSINSTW exits, DOSINSTW.NEW is started with /REPLACE, waits
   until the old process has gone, and copies itself over DOSINSTW.EXE. The next start
   deletes the DOSINSTW.NEW that is left.
*/

#ifndef DOSINST_PLATFORM_WIN32_SELF_UPDATER_H
#define DOSINST_PLATFORM_WIN32_SELF_UPDATER_H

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
