#include "ini_config_repository.h"
#include "../../lib/core/error.h"
#include "../../lib/core/str.h"
#include "../../lib/platform/file_system.h"
#include "../../model/config.h"

IniConfigRepository::IniConfigRepository( FileSystem &fs, const char *selfDir, Error &error )
  : fs_( fs ), selfDir_( selfDir ), error_( error ) {}

bool IniConfigRepository::load( Config &config ) {
  char path[160], text[2048];
  joinLocal( path, selfDir_, ConfigFile );
  if ( readText( fs_, path, text, sizeof( text ) ) < 0 ) {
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
