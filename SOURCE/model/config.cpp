#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "../lib/doslib/core/ini.h"

Config::Config() : port( 21 ) {
  server[0] = 0;
  strcpy( user, "anonymous" );
  strcpy( password, "wedos@" );
  strcpy( root, "/APPS" );
  strcpy( dest, "C:\\APPS" );
}

void Config::read( const char *ini ) {
  IniScanner scanner( ini );
  IniLine line;
  while ( scanner.next( line ) ) {
    if ( line.keyIs( "SERVER" ) ) line.copyValue( server, sizeof( server ) );
    else if ( line.keyIs( "PORT" ) ) {
      char value[8];
      line.copyValue( value, sizeof( value ) );
      port = atoi( value );
    }
    else if ( line.keyIs( "USER" ) ) line.copyValue( user, sizeof( user ) );
    else if ( line.keyIs( "PASSWORD" ) ) line.copyValue( password, sizeof( password ) );
    else if ( line.keyIs( "PATH" ) ) line.copyValue( root, sizeof( root ) );
    else if ( line.keyIs( "DEST" ) ) line.copyValue( dest, sizeof( dest ) );
  }
  int len = strlen( dest );
  if ( len > 3 && dest[len - 1] == '\\' ) dest[len - 1] = 0;
}
