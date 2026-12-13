#include <stdio.h>
#include <string.h>

#include "manifest.h"
#include "../lib/doslib/core/str.h"

Manifest::Manifest( const char *text ) : text_( text ) {}

bool Manifest::isPresent() const {
  return text_ != NULL;
}

bool Manifest::find( const char *path, uint32_t &crc, uint32_t &size ) const {
  if ( text_ == NULL ) return false;
  const char *line = text_;
  while ( *line ) {
    char name[128];
    unsigned long c, n;
    if ( sscanf( line, "%lx %lu %127s", &c, &n, name ) == 3 && samePath( name, path ) ) {
      crc = c;
      size = n;
      return true;
    }
    const char *next = strchr( line, '\n' );
    if ( next == NULL ) break;
    line = next + 1;
  }
  return false;
}
