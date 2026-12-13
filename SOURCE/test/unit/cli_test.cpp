#include <string.h>

#include "fakes.h"
#include "../../controller/cli_controller.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/platform/text_output.h"
#include "../../lib/doslib/testing/host/fake_file_system.h"
#include "../../lib/doslib/testing/host/minitest.h"
#include "../../model/build_profile.h"
#include "../../model/program_list.h"
#include "../../repository/fs/fs_installed_program_repository.h"
#include "../../repository/fs/fs_staging_area.h"
#include "../../service/catalog_service.h"
#include "../../service/install_service.h"
#include "../../service/remove_service.h"
#include "../../view/cli_view.h"

class CapturedOutput : public TextOutput {
public:
  CapturedOutput() { text[0] = 0; }
  void write( const char *s ) { strcat( text, s ); }
  char text[2000];
};

TEST( cliListAndInstallPrintTheResults ) {
  static const BuildProfile dos = { "DOS", "WEDOS", "WEDOSW", "0.3.0", false, "WEDOS Store", NULL };
  FakeStore store;
  FakeFileSystem fs;
  FakeUpdater updater;
  Error error;
  ProgramList programs;
  CapturedOutput out;
  CliView view( out );
  FsInstalledProgramRepository installed( fs, "C:\\APPS", "C:\\WEDOS", dos, error );
  FsStagingArea staging( fs, error );
  CatalogService catalog( store, installed, dos, programs, error );
  InstallService installer( store, installed, staging, updater, catalog, dos, view, error );
  RemoveService remover( installed, dos, error );
  CliController cli( catalog, installer, remover, programs, view, dos, error );
  store.add( "HELLO/INFO.INI", "NAME=Hello World\r\nVERSION=1.0\r\n" );
  store.add( "HELLO/HELLO.BAT", "x" );
  fs.makeFolder( "C:\\APPS" );

  CHECK_INT( cli.list(), 0 );
  CHECK_STR( out.text, "HELLO     Hello World                     1.0         -           new\n" );
  out.text[0] = 0;
  CHECK_INT( cli.install( "hello" ), 0 );
  CHECK_STR( out.text,
             "HELLO\\INFO.INI\nHELLO\\HELLO.BAT\nInstalling HELLO\nInstalled Hello World 1.0 to C:\\APPS\\HELLO\n" );
  out.text[0] = 0;
  CHECK_INT( cli.install( "NOPE" ), 1 );
  CHECK_STR( out.text, "No program NOPE on the server\n" );
  out.text[0] = 0;
  CHECK_INT( cli.remove( "HELLO" ), 0 );
  CHECK_STR( out.text, "Removed C:\\APPS\\HELLO\n" );
}

#include "../../controller/menu_controller.h"
#include "../../lib/doslib/platform/idle.h"
#include "../../lib/doslib/testing/host/memory_screen.h"
#include "../../lib/doslib/testing/scripted_keyboard.h"
#include "../../lib/doslib/ui/canvas.h"
#include "../../model/config.h"
#include "../../view/menu_view.h"

class NoIdle : public Idle {
public:
  void idle() {}
};

class EscAtTheEnd : public ScriptEnd {
public:
  unsigned scriptEnded() { return 0x011B; }
};

TEST( menuRemovesTheSelectedProgramAfterY ) {
  static const BuildProfile dos = { "DOS", "WEDOS", "WEDOS", "0.3.0", false, "WEDOS Store", NULL };
  FakeStore store;
  FakeFileSystem fs;
  FakeUpdater updater;
  Error error;
  ProgramList programs;
  Config config;
  strcpy( config.server, "ftp.example.org" );
  MemoryScreen screen;
  Canvas canvas( screen );
  MenuView view( canvas, config, dos );
  FsInstalledProgramRepository installed( fs, config.dest, "C:\\WEDOS", dos, error );
  FsStagingArea staging( fs, error );
  CatalogService catalog( store, installed, dos, programs, error );
  InstallService installer( store, installed, staging, updater, catalog, dos, view, error );
  RemoveService remover( installed, dos, error );
  EscAtTheEnd end;
  ScriptedKeyboard keys( "5000 5300 0079", end );
  NoIdle idle;
  MenuController menu( catalog, installer, remover, programs, view, keys, idle, config, dos, error );
  store.add( "HELLO/INFO.INI", "NAME=Hello\r\nVERSION=1.0\r\n" );
  fs.add( "C:\\APPS\\OLD\\INFO.INI", "VERSION=0.1\r\n" );

  menu.run();
  CHECK( !fs.exists( "C:\\APPS\\OLD" ) );
  CHECK_INT( programs.count(), 1 );
  CHECK_STR( screen.text( 0 ), " WEDOS Store 0.3.0  -  ftp.example.org:21/APPS  ->  C:\\APPS" );
  CHECK_STR( screen.text( 2 ), " Hello                              HELLO     1.0         -           new" );
  CHECK_STR( screen.text( 23 ), " Removed OLD" );
}
