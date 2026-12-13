#include <string.h>

#include "game_metadata.h"
#include "../lib/doslib/core/ini.h"
#include "../lib/doslib/core/str.h"

bool GameMetadata::isReplaceable( const char *text ) {
  if ( text == NULL ) return true;
  return strncmp( skipBlank( text ), GameMetadataMark, sizeof( GameMetadataMark ) - 1 ) == 0;
}

struct MetadataKey {
  const char *name;
  bool escaped;
};

class MetadataWriter {
public:
  explicit MetadataWriter( char *out ) : out_( out ), length_( 0 ) { out_[0] = 0; }

  void line( const char *text ) {
    append( text, (int)strlen( text ), false );
    append( "\r\n", 2, false );
  }

  void field( const char *key, const IniLine &line, bool escape ) {
    if ( line.valueLength == 0 ) return;
    append( key, (int)strlen( key ), false );
    append( "=", 1, false );
    append( line.value, line.valueLength, escape );
    append( "\r\n", 2, false );
  }

  unsigned length() const { return length_; }

private:
  void append( const char *text, int length, bool escape ) {
    for ( int i = 0; i < length; i++ ) {
      if ( escape && text[i] == '\\' ) put( '\\' );
      put( text[i] );
    }
  }

  void put( char c ) {
    if ( length_ >= GameMetadata::Size - 1 ) return;
    out_[length_++] = c;
    out_[length_] = 0;
  }

  char *out_;
  unsigned length_;
};

unsigned GameMetadata::fromInfo( const char *info, char *out ) {
  static const MetadataKey Keys[] = {
    { "NAME", false }, { "GENRE", false }, { "YEAR", false }, { "DESCRIPTION", true }
  };
  MetadataWriter writer( out );
  writer.line( GameMetadataMark );
  writer.line( "[GAME]" );
  for ( unsigned k = 0; k < sizeof( Keys ) / sizeof( Keys[0] ); k++ ) {
    IniScanner scanner( info );
    IniLine line;
    while ( scanner.next( line ) ) {
      if ( line.keyIs( Keys[k].name ) ) {
        writer.field( Keys[k].name, line, Keys[k].escaped );
        break;
      }
    }
  }
  return writer.length();
}
