#include <string.h>

#include "ini_config_repository.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/core/str.h"
#include "../../lib/doslib/platform/file_system.h"
#include "../../model/config.h"

IniConfigRepository::IniConfigRepository( FileSystem &fs, const char *selfDir, const char *formerFolder, Error &error )
  : fs_( fs ), selfDir_( selfDir ), formerFolder_( formerFolder ), error_( error ) {}

bool IniConfigRepository::load( Config &config ) {
  char path[160], text[2048];
  joinLocal( path, selfDir_, ConfigFile );
  if ( readText( fs_, path, text, sizeof( text ) ) < 0 && !adoptFormer( path, text, sizeof( text ) ) ) {
    error_.set( "Cannot read %s", path );
    return false;
  }
  config.read( text );
  if ( config.server[0] == 0 ) {
    error_.set( "SERVER is missing from %s", path );
    return false;
  }
  return true;
}

bool IniConfigRepository::adoptFormer( const char *path, char *text, unsigned size ) {
  if ( formerFolder_ == NULL ) return false;
  char parent[160], folder[160], former[160];
  strcpy( parent, selfDir_ );
  char *slash = strrchr( parent, '\\' );
  if ( slash == NULL ) return false;
  if ( slash == parent + 2 ) slash[1] = 0;
  else *slash = 0;
  joinLocal( folder, parent, formerFolder_ );
  joinLocal( former, folder, FormerConfigFile );
  int length = readText( fs_, former, text, size );
  return length >= 0 && writeFile( fs_, path, text, (unsigned)length );
}
