#include <string.h>

#include "../../lib/doslib/testing/host/minitest.h"
#include "../../model/build_profile.h"
#include "../../model/config.h"
#include "../../model/game_metadata.h"
#include "../../model/install_list.h"
#include "../../model/manifest.h"
#include "../../model/program.h"

TEST( programStatusComparesTheVersions ) {
  Program p;
  p.clear();
  p.readServerInfo( "[program]\r\nname = Hello World\r\nversion=1.1\r\nplatform=DOS\r\n" );
  CHECK_STR( p.name, "Hello World" );
  CHECK_STR( p.platform, "DOS" );
  CHECK_INT( p.status(), StatusLocalOnly );
  p.onServer = true;
  CHECK_INT( p.status(), StatusNew );
  p.readInstalledInfo( "NAME=Other\r\nVERSION=1.0\r\n" );
  CHECK_STR( p.name, "Hello World" );
  CHECK_INT( p.status(), StatusUpdate );
  strcpy( p.local, "1.1" );
  CHECK_INT( p.status(), StatusInstalled );
  CHECK_STR( statusText( StatusUpdate ), "UPDATE" );
}

TEST( gameMetadataComesFromTheInfoIni ) {
  char text[GameMetadata::Size];
  unsigned length = GameMetadata::fromInfo(
      "[program]\r\nname=Hello World\r\ndescription=Says C:\\HELLO\r\nversion=1.1\r\nplatform=DOS\r\n"
      "genre=Tool\r\nyear=2026\r\n",
      text );
  CHECK_STR( text, "; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Hello World\r\nGENRE=Tool\r\nYEAR=2026\r\n"
                   "DESCRIPTION=Says C:\\\\HELLO\r\n" );
  CHECK_INT( length, strlen( text ) );
}

TEST( gameMetadataLeavesOutWhatTheInfoIniHasNot ) {
  char text[GameMetadata::Size];
  GameMetadata::fromInfo( "NAME=Old\r\nGENRE=\r\nVERSION=1\r\n", text );
  CHECK_STR( text, "; Written by WEDOS from INFO.INI\r\n[GAME]\r\nNAME=Old\r\n" );
}

TEST( gameMetadataStopsAtItsSize ) {
  char info[2 * GameMetadata::Size], text[GameMetadata::Size];
  strcpy( info, "DESCRIPTION=" );
  memset( info + 12, 'x', sizeof( info ) - 13 );
  info[sizeof( info ) - 1] = 0;
  CHECK_INT( GameMetadata::fromInfo( info, text ), GameMetadata::Size - 1 );
  CHECK_INT( strlen( text ), GameMetadata::Size - 1 );
}

TEST( gameMetadataReplacesOnlyItsOwn ) {
  CHECK( GameMetadata::isReplaceable( NULL ) );
  CHECK( GameMetadata::isReplaceable( "; Written by WEDOS from INFO.INI\r\n[GAME]\r\n" ) );
  CHECK( !GameMetadata::isReplaceable( "[GAME]\r\nNAME=Mine\r\n" ) );
  CHECK( !GameMetadata::isReplaceable( "" ) );
}

TEST( manifestFindsAPathInAnyCase ) {
  Manifest manifest( "cbf43926 9 HELLO.BAT\n00000001 3 data/readme.txt\n" );
  uint32_t crc, size;
  CHECK( manifest.find( "DATA\\README.TXT", crc, size ) );
  CHECK( crc == 1 && size == 3 );
  CHECK( !manifest.find( "NONE", crc, size ) );
  CHECK( !Manifest( NULL ).find( "HELLO.BAT", crc, size ) );
}

TEST( installListGivesTheStaleFiles ) {
  InstallList before( "HELLO.BAT\r\nDATA\\README.TXT\r\n..\\ESCAPE.TXT\r\nOLD.TXT\r\n" );
  InstallList after( "hello.bat\r\nNEW.TXT\r\n" );
  char rel[InstallList::PathSize];
  CHECK( before.nextMissingFrom( after, rel ) );
  CHECK_STR( rel, "DATA\\README.TXT" );
  CHECK( before.nextMissingFrom( after, rel ) );
  CHECK_STR( rel, "OLD.TXT" );
  CHECK( !before.nextMissingFrom( after, rel ) );
}

TEST( configKeepsTheDefaults ) {
  Config config;
  config.read( "SERVER=ftp.example.org\r\nPORT=2121\r\nDEST=D:\\GAMES\\\r\n" );
  CHECK_STR( config.server, "ftp.example.org" );
  CHECK_INT( config.port, 2121 );
  CHECK_STR( config.dest, "D:\\GAMES" );
  CHECK_STR( config.user, "anonymous" );
  CHECK_STR( config.root, "/APPS" );
}

TEST( buildProfilesAcceptTheirPlatforms ) {
  BuildProfile dos = { "DOS", "WEDOS", "WEDOSW", "1.0", false, "WEDOS Store", NULL };
  BuildProfile win32 = { "WIN32", "WEDOSW", "WEDOS", "1.0", true, "WEDOS Store for Windows", NULL };
  CHECK( dos.accepts( "" ) && dos.accepts( "dos" ) && !dos.accepts( "WIN32" ) );
  CHECK( win32.accepts( "DOS" ) && win32.accepts( "WIN32" ) && !win32.accepts( "OS2" ) );
  CHECK( dos.isSelf( "wedos" ) && dos.isOther( "WEDOSW" ) );
}
