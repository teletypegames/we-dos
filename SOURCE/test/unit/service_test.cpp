#include <string.h>

#include "fakes.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/testing/host/fake_file_system.h"
#include "../../lib/doslib/testing/host/minitest.h"
#include "../../model/build_profile.h"
#include "../../model/program_list.h"
#include "../../repository/fs/fs_installed_program_repository.h"
#include "../../repository/fs/fs_staging_area.h"
#include "../../repository/fs/ini_config_repository.h"
#include "../../model/config.h"
#include "../../service/catalog_service.h"
#include "../../service/install_service.h"
#include "../../service/remove_service.h"

static const BuildProfile Dos = { "DOS", "WEDOS", "WEDOSW", "0.3.0", false, "WEDOS Store", NULL };

/* WEDOS with its layers on a fake store and a fake disk. */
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
    : installed( fs, "C:\\APPS", "C:\\WEDOS", profile, error ), staging( fs, error ),
      catalog( store, installed, profile, programs, error ),
      installer( store, installed, staging, updater, catalog, profile, progress, error ),
      remover( installed, profile, error ) {
    fs.add( "C:\\WEDOS\\WEDOS.EXE", "old exe" );
    fs.add( "C:\\WEDOS\\WEDOS.CFG", "SERVER=x" );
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
  t.store.add( "WEDOSW/INFO.INI", "VERSION=9\r\n" );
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
  BuildProfile win32 = { "WIN32", "WEDOSW", "WEDOS", "0.3.0", true, "WEDOS Store for Windows", NULL };
  Installer t( win32 );
  t.store.add( "WINONLY/INFO.INI", "VERSION=1\r\nPLATFORM=WIN32\r\n" );
  t.store.add( "HELLO/INFO.INI", "VERSION=1\r\nPLATFORM=DOS\r\n" );
  t.store.add( "WEDOS/INFO.INI", "VERSION=9\r\n" );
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

TEST( installWritesAMetadataIniForGmenu ) {
  Installer t;
  addHello( t.store, "NAME=Hello\r\nDESCRIPTION=Says hello\r\nVERSION=1.0\r\nGENRE=Tool\r\nYEAR=2026\r\n" );
  t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\METADATA.INI" ),
             "; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Hello\r\n"
             "GENRE=Tool\r\nYEAR=2026\r\nDESCRIPTION=Says hello\r\n" );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\INSTALL.LST" ), "INFO.INI\r\nHELLO.BAT\r\nDATA\\README.TXT\r\n" );
}

TEST( updateRewritesItsOwnMetadataIniAndRemoveDeletesIt ) {
  Installer t;
  addHello( t.store, "NAME=Hello\r\nVERSION=2\r\nYEAR=2026\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\INFO.INI", "NAME=Hello\r\nVERSION=1\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\INSTALL.LST", "INFO.INI\r\nHELLO.BAT\r\nOLD.TXT\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\METADATA.INI", "; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Hello\r\n" );
  Program &p = t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\METADATA.INI" ),
             "; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Hello\r\nYEAR=2026\r\n" );
  CHECK( t.remover.remove( p ) );
  CHECK( !t.fs.exists( "C:\\APPS\\HELLO" ) );
}

TEST( installKeepsAMetadataIniWedosDidNotWrite ) {
  Installer t;
  addHello( t.store, "NAME=Hello\r\nVERSION=2\r\nGENRE=Tool\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\INFO.INI", "VERSION=1\r\n" );
  t.fs.add( "C:\\APPS\\HELLO\\METADATA.INI", "[GAME]\r\nNAME=My Hello\r\n" );
  t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\METADATA.INI" ), "[GAME]\r\nNAME=My Hello\r\n" );
}

TEST( installKeepsTheMetadataIniOfTheStoreFolder ) {
  Installer t;
  addHello( t.store, "NAME=Hello\r\nVERSION=1\r\n" );
  t.store.add( "HELLO/METADATA.INI", "[GAME]\r\nNAME=Shipped\r\nRUN=HELLO.BAT\r\n" );
  t.install( "HELLO" );
  CHECK( t.installed_ );
  CHECK_STR( t.fs.data( "C:\\APPS\\HELLO\\METADATA.INI" ), "[GAME]\r\nNAME=Shipped\r\nRUN=HELLO.BAT\r\n" );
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
  t.store.add( "WEDOS/INFO.INI", "VERSION=9.9.9\r\n" );
  t.store.add( "WEDOS/WEDOS.EXE", "new exe" );
  t.store.add( "WEDOS/WEDOS.CFG", "SERVER=other" );
  t.fs.lock( "C:\\WEDOS\\WEDOS.EXE" );
  Program &p = t.install( "WEDOS" );
  CHECK( t.installed_ );
  CHECK( t.updater.deferred );
  CHECK_STR( t.fs.data( "C:\\WEDOS\\WEDOS.CFG" ), "SERVER=x" );
  CHECK_STR( p.local, "9.9.9" );
  CHECK( !t.fs.exists( "C:\\APPS\\WEDOS" ) );
  CHECK( !t.fs.exists( "C:\\WEDOS\\METADATA.INI" ) );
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

TEST( removeFormerDeletesTheDosinstFolder ) {
  BuildProfile dos = Dos;
  dos.formerFolder = "DOSINST";
  Installer t( dos );
  t.fs.add( "C:\\APPS\\DOSINST\\INFO.INI", "VERSION=0.6.1\r\n" );
  t.fs.add( "C:\\APPS\\DOSINST\\DOSINST.EXE", "old" );
  t.remover.removeFormer();
  CHECK( !t.fs.exists( "C:\\APPS\\DOSINST" ) );
  t.remover.removeFormer();
  CHECK_STR( t.error.text(), "" );
}

TEST( removeFormerLeavesEverythingWithoutAFormerName ) {
  Installer t;
  t.fs.add( "C:\\APPS\\DOSINST\\INFO.INI", "VERSION=0.6.1\r\n" );
  t.remover.removeFormer();
  CHECK( t.fs.exists( "C:\\APPS\\DOSINST\\INFO.INI" ) );
}

TEST( removeDeletesTheFolderButNotWedos ) {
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
  p.setDir( "WEDOS" );
  CHECK( !t.remover.remove( p ) );
  CHECK_STR( t.error.text(), "WEDOS does not remove itself" );
}

TEST( configAdoptsTheDosinstCfgBesideIt ) {
  FakeFileSystem fs;
  Error error;
  fs.add( "C:\\APPS\\DOSINST\\DOSINST.CFG", "SERVER=old.example\r\nDEST=C:\\APPS\r\n" );
  fs.add( "C:\\APPS\\WEDOS\\WEDOS.EXE", "exe" );
  IniConfigRepository configs( fs, "C:\\APPS\\WEDOS", "DOSINST", error );
  Config config;
  CHECK( configs.load( config ) );
  CHECK_STR( config.server, "old.example" );
  CHECK( fs.exists( "C:\\APPS\\WEDOS\\WEDOS.CFG" ) );
}

TEST( configAdoptsAtTheRootOfTheDrive ) {
  FakeFileSystem fs;
  Error error;
  fs.add( "C:\\DOSINST\\DOSINST.CFG", "SERVER=root.example\r\n" );
  fs.add( "C:\\WEDOS\\WEDOS.EXE", "exe" );
  IniConfigRepository configs( fs, "C:\\WEDOS", "DOSINST", error );
  Config config;
  CHECK( configs.load( config ) );
  CHECK_STR( config.server, "root.example" );
}

TEST( configWithoutEitherFileSaysSo ) {
  FakeFileSystem fs;
  Error error;
  fs.add( "C:\\APPS\\WEDOS\\WEDOS.EXE", "exe" );
  IniConfigRepository configs( fs, "C:\\APPS\\WEDOS", "DOSINST", error );
  Config config;
  CHECK( !configs.load( config ) );
  CHECK_STR( error.text(), "Cannot read C:\\APPS\\WEDOS\\WEDOS.CFG" );
}
