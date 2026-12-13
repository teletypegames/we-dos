#include <string.h>

#include "install_list.h"
#include "../lib/doslib/core/str.h"

InstallList::InstallList( const char *text ) : text_( text ), pos_( text ) {}

static const char *readPath( const char *line, char *out ) {
  int n = 0;
  while ( line[n] && line[n] != '\r' && line[n] != '\n' && n < InstallList::PathSize - 1 ) {
    out[n] = line[n];
    n++;
  }
  out[n] = 0;
  line += n;
  while ( *line == '\r' || *line == '\n' ) line++;
  return line;
}

bool InstallList::contains( const char *path ) const {
  const char *line = text_;
  while ( *line ) {
    char entry[PathSize];
    line = readPath( line, entry );
    if ( samePath( entry, path ) ) return true;
  }
  return false;
}

bool InstallList::next( char *out ) {
  if ( *pos_ == 0 ) return false;
  pos_ = readPath( pos_, out );
  return true;
}

bool InstallList::nextMissingFrom( const InstallList &other, char *out ) {
  while ( next( out ) ) {
    if ( out[0] && strstr( out, ".." ) == NULL && !other.contains( out ) ) return true;
  }
  return false;
}
