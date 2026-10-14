#include <string.h>

#include "../../lib/testing/host/minitest.h"
#include "../../model/build_profile.h"
#include "../../model/config.h"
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
  BuildProfile dos = { "DOS", "DOSINST", "DOSINSTW", "1.0", false, "DOSInst Store" };
  BuildProfile win32 = { "WIN32", "DOSINSTW", "DOSINST", "1.0", true, "DOSInst Store for Windows" };
  CHECK( dos.accepts( "" ) && dos.accepts( "dos" ) && !dos.accepts( "WIN32" ) );
  CHECK( win32.accepts( "DOS" ) && win32.accepts( "WIN32" ) && !win32.accepts( "OS2" ) );
  CHECK( dos.isSelf( "dosinst" ) && dos.isOther( "DOSINSTW" ) );
}
