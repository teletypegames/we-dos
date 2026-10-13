#include <string.h>

#include "fakes.h"
#include "../../lib/core/error.h"
#include "../../lib/testing/host/fake_file_system.h"
#include "../../lib/testing/host/minitest.h"
#include "../../model/build_profile.h"
#include "../../model/program_list.h"
#include "../../repository/fs/fs_installed_program_repository.h"
#include "../../repository/fs/fs_staging_area.h"
#include "../../service/catalog_service.h"
#include "../../service/install_service.h"
#include "../../service/remove_service.h"

static const BuildProfile Dos = { "DOS", "DOSINST", "DOSINSTW", "0.3.0", false, "DOSInst Store" };

/* DOSINST with its layers on a fake store and a fake disk. */
struct Installer {
  FakeStore store;
  FakeFileSystem fs;
  FakeUpdater updater;
  SilentProgress progress;
  Error error;
  ProgramList programs;
  FsInstalledProgramRepository installed;
  FsStagingArea staging;
  CatalogService catalog;
  InstallService installer;
  RemoveService remover;

  explicit Installer( const BuildProfile &profile = Dos )
    : installed( fs, "C:\\APPS", "C:\\DOSINST", profile, error ), staging( fs, error ),
      catalog( store, installed, profile, programs, error ),
      installer( store, installed, staging, updater, catalog, profile, progress, error ),
      remover( installed, profile, error ) {
    fs.add( "C:\\DOSINST\\DOSINST.EXE", "old exe" );
    fs.add( "C:\\DOSINST\\DOSINST.CFG", "SERVER=x" );
    fs.makeFolder( "C:\\APPS" );
  }

  Program &install( const char *dir ) {
    catalog.load();
    Program *p = programs.find( dir );
    CHECK( p != NULL );
    installed_ = p && installer.install( *p );
    return *p;
  }

  bool installed_;
};

static void addHello( FakeStore &store, const char *version ) {
  store.add( "HELLO/INFO.INI", version );
  store.add( "HELLO/HELLO.BAT", "@echo hello\r\n" );
  store.add( "HELLO/DATA/README.TXT", "read me\r\n" );
}

TEST( catalogListsWhatRunsHereAndWhatIsInstalled ) {
  Installer t;
  t.store.add( "HELLO/INFO.INI", "NAME=Hello\r\nVERSION=1.1\r\n" );
  t.store.add( "WINONLY/INFO.INI", "NAME=Windows\r\nVERSION=1\r\nPLATFORM=WIN32\r\n" );
  t.store.add( "DOSINSTW/INFO.INI", "VERSION=9\r\n" );
  t.store.add( "NOINFO/X.TXT", "x" );
  t.store.add( "ABC/INFO.INI", "VERSION=2\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\INFO.INI", "VERSION=1.0\r\n" );
  t.fs.add( "C:\\APPS\\OLD\\INFO.INI", "NAME=Old one\r\nVERSION=0.1\r\n" );
  t.fs.add( "C:\\APPS\\NOTPROG\\X.TXT", "x" );
  CHECK( t.catalog.load() );
  CHECK_INT( t.programs.count(), 3 );
  CHECK_STR( t.programs.at( 0 ).dir, "ABC" );
  CHECK_STR( t.programs.at( 0 ).name, "ABC" );
  CHECK_STR( t.programs.at( 1 ).dir, "HELLO" );
  CHECK_INT( t.programs.at( 1 ).status(), StatusUpdate );
  CHECK_STR( t.programs.at( 2 ).name, "Old one" );
  CHECK_INT( t.programs.at( 2 ).status(), StatusLocalOnly );
}

TEST( catalogOfTheWin32BuildHasBothPlatforms ) {
  BuildProfile win32 = { "WIN32", "DOSINSTW", "DOSINST", "0.3.0", true, "DOSInst Store for Windows" };
  Installer t( win32 );
  t.store.add( "WINONLY/INFO.INI", "VERSION=1\r\nPLATFORM=WIN32\r\n" );
  t.store.add( "HELLO/INFO.INI", "VERSION=1\r\nPLATFORM=DOS\r\n" );
  t.store.add( "DOSINST/INFO.INI", "VERSION=9\r\n" );
  t.catalog.load();
  CHECK_INT( t.programs.count(), 2 );
}

TEST( catalogFailsOffline ) {
  Installer t;
  t.store.online = false;
  t.fs.add( "C:\\APPS\\OLD\\INFO.INI", "VERSION=0.1\r\n" );
  CHECK( !t.catalog.load() );
  CHECK_INT( t.programs.count(), 1 );
}

TEST( installCopiesTheFolderAndListsItsFiles ) {
  Installer t;
  addHello( t.store, "NAME=Hello\r\nVERSION=1.0\r\n" );
  t.store.addManifest( "HELLO" );
  Program &p = t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\DATA\\README.TXT" ), "read me\r\n" );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\INSTALL.LST" ), "INFO.INI\r\nHELLO.BAT\r\nDATA\\README.TXT\r\n" );
  CHECK( !t.fs.has( "C:\\APPS\\HELLO\\FILES.LST" ) );
  CHECK( !t.fs.exists( "C:\\APPS\\_DINEW" ) );
  CHECK_STR( p.local, "1.0" );
  CHECK_INT( t.fs.openCount(), 0 );
}

TEST( installChecksTheSizeOfFilesMissingFromTheManifest ) {
  Installer t;
  addHello( t.store, "VERSION=1.0\r\n" );
  t.store.addManifest( "HELLO" );
  t.store.add( "HELLO/EXTRA.TXT", "only its size is known" );
  t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\EXTRA.TXT" ), "only its size is known" );
}

TEST( installStopsAtABadFileAndKeepsTheOldOne ) {
  Installer t;
  t.store.add( "HELLO/INFO.INI", "VERSION=1.2\r\n" );
  t.store.add( "HELLO/FILES.LST", "12345678 13 HELLO.BAT\n" );
  t.store.add( "HELLO/HELLO.BAT", "@echo hello\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\INFO.INI", "VERSION=1.1\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\HELLO.BAT", "old" );
  Program &p = t.install( "HELLO" );
  CHECK( !t.installed_ );
  CHECK_STR( t.error.text(), "HELLO\\HELLO.BAT: bad checksum" );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\HELLO.BAT" ), "old" );
  CHECK_STR( p.local, "1.1" );
  CHECK( !t.fs.exists( "C:\\APPS\\_DINEW" ) );
}

TEST( updateDeletesWhatTheNewVersionHasNot ) {
  Installer t;
  t.store.add( "HELLO/INFO.INI", "VERSION=2\r\n" );
  t.store.add( "HELLO/HELLO.BAT", "new" );
  t.fs.add( "C:\\APPS\\HELLO\\INFO.INI", "VERSION=1\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\HELLO.BAT", "old" );
  t.fs.add( "C:\\APPS\\HELLO\\DATA\\README.TXT", "old data" );
  t.fs.add( "C:\\APPS\\HELLO\\SAVE.DAT", "mine" );
  t.fs.add( "C:\\APPS\\HELLO\\INSTALL.LST", "INFO.INI\r\nHELLO.BAT\r\nDATA\\README.TXT\r\n" );
  t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\HELLO.BAT" ), "new" );
  CHECK( !t.fs.exists( "C:\\APPS\\HELLO\\DATA" ) );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\SAVE.DAT" ), "mine" );
}

TEST( selfUpdateKeepsTheConfigAndDefersALockedExe ) {
  Installer t;
  t.store.add( "DOSINST/INFO.INI", "VERSION=9.9.9\r\n" );
  t.store.add( "DOSINST/DOSINST.EXE", "new exe" );
  t.store.add( "DOSINST/DOSINST.CFG", "SERVER=other" );
  t.fs.lock( "C:\\DOSINST\\DOSINST.EXE" );
  Program &p = t.install( "DOSINST" );
  CHECK( t.installed_ );
  CHECK( t.updater.deferred );
  CHECK_STR( t.fs.data( "C:\\DOSINST\\DOSINST.CFG" ), "SERVER=x" );
  CHECK_STR( p.local, "9.9.9" );
  CHECK( !t.fs.exists( "C:\\APPS\\DOSINST" ) );
}

TEST( installNeedsAnInfoIni ) {
  Installer t;
  t.store.add( "HELLO/INFO.INI", "VERSION=1\r\n" );
  t.catalog.load();
  FakeStore empty;
  empty.add( "HELLO/HELLO.BAT", "x" );
  Program *p = t.programs.find( "HELLO" );
  SilentProgress progress;
  InstallService installer( empty, t.installed, t.staging, t.updater, t.catalog, Dos, progress, t.error );
  CHECK( !installer.install( *p ) );
  CHECK_STR( t.error.text(), "No INFO.INI in HELLO on the server" );
  CHECK( !t.fs.exists( "C:\\APPS\\_DINEW" ) );
}

TEST( removeDeletesTheFolderButNotDosinst ) {
  Installer t;
  t.fs.add( "C:\\APPS\\OLD\\INFO.INI", "VERSION=1\r\n" );
  t.fs.add( "C:\\APPS\\OLD\\SUB\\A.TXT", "a" );
  Program p;
  p.clear();
  p.setDir( "OLD" );
  CHECK( t.remover.remove( p ) );
  CHECK( !t.fs.exists( "C:\\APPS\\OLD" ) );
  CHECK( !t.remover.remove( p ) );
  CHECK_STR( t.error.text(), "OLD is not installed" );
  p.setDir( "DOSINST" );
  CHECK( !t.remover.remove( p ) );
  CHECK_STR( t.error.text(), "DOSINST does not remove itself" );
}
