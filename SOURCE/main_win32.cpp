/*
   DOSINSTW.EXE: the Win32 machine (Winsock, a console of its own). The test build
   (build.sh test) takes the menu's keys from TESTKEYS and saves the screen to SCREEN.BIN
   when they run out.
*/

#include <stdlib.h>

#include "app/dosinst.h"
#include "app/version.h"
#include "lib/platform/win32/console_keyboard.h"
#include "lib/platform/win32/console_screen.h"
#include "lib/platform/win32/win32_clock.h"
#include "lib/platform/dos/dos_file_system.h"
#include "lib/platform/stdio_text_output.h"
#include "lib/testing/scripted_keyboard.h"
#include "lib/testing/screen_dump.h"
#include "lib/ui/keys.h"
#include "model/build_profile.h"
#include "platform/win32/win32_self_updater.h"
#include "platform/exe_dir.h"
#include "platform/win32/winsock_network.h"

static const BuildProfile Profile = { "WIN32", "DOSINSTW", "DOSINST", Version, true, "DOSInst Store for Windows" };

class DumpAndEsc : public ScriptEnd {
public:
  DumpAndEsc( Screen &screen, FileSystem &fs ) : screen_( screen ), fs_( fs ) {}
  unsigned scriptEnded() {
    dumpScreen( screen_, fs_, "SCREEN.BIN" );
    return KeyEscCode;
  }

private:
  Screen &screen_;
  FileSystem &fs_;
};

int main( int argc, char *argv[] ) {
  static WinsockNetwork network;
  static Win32Clock clock;
  static DosFileSystem fs;
  static ConsoleScreen screen;
  static Win32SelfUpdater updater;
  static StdioTextOutput out;
#ifdef TEST
  static DumpAndEsc end( screen, fs );
  static ScriptedKeyboard keyboard( getenv( "TESTKEYS" ), end );
#else
  static ConsoleKeyboard keyboard;
#endif
  static char selfDir[128];
  exeDir( argv[0], selfDir, sizeof( selfDir ) );
  Machine machine = { network, clock, fs, screen, keyboard, updater, out, Profile, selfDir };
  return runDosinst( machine, argc, argv );
}
