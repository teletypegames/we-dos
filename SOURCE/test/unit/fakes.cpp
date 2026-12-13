#include <stdio.h>
#include <string.h>

#include "fakes.h"
#include "../../lib/doslib/core/crc32.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/core/name_list.h"
#include "../../lib/doslib/core/str.h"
#include "../../lib/doslib/net/byte_sink.h"

FakeStore::FakeStore() : connects( 0 ), online( true ), count_( 0 ), manifestCount_( 0 ) {}

void FakeStore::add( const char *path, const char *content ) {
  paths_[count_] = path;
  contents_[count_++] = content;
}

void FakeStore::addManifest( const char *dir ) {
  char *m = manifests_[manifestCount_];
  char *path = manifestPaths_[manifestCount_++];
  size_t dirLen = strlen( dir );
  m[0] = 0;
  for ( int i = 0; i < count_; i++ ) {
    if ( strncmp( paths_[i], dir, dirLen ) || paths_[i][dirLen] != '/' ) continue;
    Crc32 crc;
    crc.update( contents_[i], strlen( contents_[i] ) );
    char line[80];
    snprintf( line, sizeof( line ), "%08lx %lu %s\n", (unsigned long)crc.value(), (unsigned long)strlen( contents_[i] ),
              paths_[i] + dirLen + 1 );
    strcat( m, line );
  }
  snprintf( path, sizeof( manifestPaths_[0] ), "%s/FILES.LST", dir );
  add( path, m );
}

int FakeStore::find( const char *path ) const {
  for ( int i = 0; i < count_; i++ ) {
    if ( samePath( paths_[i], path ) ) return i;
  }
  return -1;
}

bool FakeStore::connect() {
  connects++;
  return online;
}

void FakeStore::disconnect() {}

void FakeStore::shutdown() {}

void FakeStore::children( const char *folder, NameList &names ) {
  size_t len = strlen( folder );
  for ( int i = 0; i < count_; i++ ) {
    const char *p = paths_[i];
    if ( len ) {
      if ( strncmp( p, folder, len ) || p[len] != '/' ) continue;
      p += len + 1;
    }
    char name[16];
    int n = 0;
    while ( p[n] && p[n] != '/' && n < 15 ) name[n] = p[n], n++;
    name[n] = 0;
    if ( !names.contains( name ) ) names.add( name );
  }
}

int FakeStore::listPrograms( NameList &names ) {
  names.clear();
  children( "", names );
  return names.count();
}

RemoteProgramRepository::Fetch FakeStore::read( const char *dir, const char *name, char *buf, unsigned size ) {
  char path[64];
  snprintf( path, sizeof( path ), "%s/%s", dir, name );
  int i = find( path );
  if ( i < 0 ) return Missing;
  copyStr( buf, contents_[i], size );
  return Fetched;
}

RemoteProgramRepository::Fetch FakeStore::readInfo( const char *dir, char *buf, unsigned size ) {
  return read( dir, "INFO.INI", buf, size );
}

RemoteProgramRepository::Fetch FakeStore::readManifest( const char *dir, char *buf, unsigned size ) {
  return read( dir, "FILES.LST", buf, size );
}

void FakeStore::describe( const char *dir, const char *rel, char *out ) {
  strcpy( out, dir );
  if ( *rel == 0 ) return;
  char *d = out + strlen( out );
  *d++ = '/';
  for ( ; *rel; rel++ ) *d++ = *rel == '\\' ? '/' : *rel;
  *d = 0;
}

int FakeStore::listFolder( const char *dir, const char *rel, NameList &names ) {
  char folder[64];
  describe( dir, rel, folder );
  names.clear();
  children( folder, names );
  return names.count();
}

int FakeStore::isFolder( const char *dir, const char *rel ) {
  char path[64];
  describe( dir, rel, path );
  return find( path ) < 0 ? 1 : 0;
}

int FakeStore::fileSize( const char *dir, const char *rel, unsigned long &size ) {
  char path[64];
  describe( dir, rel, path );
  int i = find( path );
  if ( i < 0 ) return 0;
  size = strlen( contents_[i] );
  return 1;
}

bool FakeStore::download( const char *dir, const char *rel, ByteSink &sink, const char * ) {
  char path[64];
  Error error;
  describe( dir, rel, path );
  int i = find( path );
  return i >= 0 && sink.write( contents_[i], strlen( contents_[i] ), error );
}
