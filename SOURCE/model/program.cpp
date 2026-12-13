#include <string.h>

#include "program.h"
#include "../lib/doslib/core/ini.h"
#include "../lib/doslib/core/str.h"

const char *statusText( InstallStatus status ) {
  static const char *const texts[] = { "new", "installed", "UPDATE", "local only" };
  return texts[status];
}

void Program::clear() {
  memset( this, 0, sizeof( *this ) );
}

void Program::setDir( const char *folder ) {
  copyStr( dir, folder, sizeof( dir ) );
}

const char *Program::title() const {
  return name[0] ? name : dir;
}

bool Program::isInstalled() const {
  return local[0] != 0;
}

InstallStatus Program::status() const {
  if ( !onServer ) return StatusLocalOnly;
  if ( !isInstalled() ) return StatusNew;
  if ( cmpi( local, version ) == 0 ) return StatusInstalled;
  return StatusUpdate;
}

void Program::readServerInfo( const char *ini ) {
  IniScanner scanner( ini );
  IniLine line;
  while ( scanner.next( line ) ) {
    if ( line.keyIs( "NAME" ) ) line.copyValue( name, sizeof( name ) );
    else if ( line.keyIs( "DESCRIPTION" ) ) line.copyValue( desc, sizeof( desc ) );
    else if ( line.keyIs( "VERSION" ) ) line.copyValue( version, sizeof( version ) );
    else if ( line.keyIs( "PLATFORM" ) ) line.copyValue( platform, sizeof( platform ) );
  }
}

void Program::readInstalledInfo( const char *ini ) {
  IniScanner scanner( ini );
  IniLine line;
  while ( scanner.next( line ) ) {
    if ( line.keyIs( "VERSION" ) ) line.copyValue( local, sizeof( local ) );
    else if ( line.keyIs( "NAME" ) && name[0] == 0 ) line.copyValue( name, sizeof( name ) );
    else if ( line.keyIs( "DESCRIPTION" ) && desc[0] == 0 ) line.copyValue( desc, sizeof( desc ) );
  }
}
