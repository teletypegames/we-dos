#include <stdlib.h>
#include <string.h>

#include "ftp_program_repository.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/core/name_list.h"
#include "../../lib/doslib/core/progress.h"
#include "../../lib/doslib/core/str.h"
#include "../../lib/doslib/net/byte_sink.h"
#include "../../lib/doslib/platform/network.h"
#include "../../model/config.h"
#include "../../model/manifest.h"
#include "../../model/program.h"

FtpProgramRepository::FtpProgramRepository( Network &net, Clock &clock, const Config &config, Progress &progress,
                                            Error &error )
  : net_( net ), config_( config ), progress_( progress ), error_( error ), ftp_( net, clock, error ), netUp_( false ) {
}

bool FtpProgramRepository::startNetwork() {
  if ( netUp_ ) return true;
  const char *err = net_.start();
  if ( err ) {
    error_.set( "%s", err );
    return false;
  }
  netUp_ = true;
  reportf( progress_, "Resolving %s", config_.server );
  if ( !net_.resolve( config_.server, ip_ ) ) {
    shutdown();
    error_.set( "Cannot resolve %s", config_.server );
    return false;
  }
  return true;
}

bool FtpProgramRepository::connect() {
  if ( !startNetwork() ) return false;
  reportf( progress_, "Connecting to %s", config_.server );
  return ftp_.open( config_.server, ip_, config_.port, config_.user, config_.password );
}

void FtpProgramRepository::disconnect() {
  ftp_.close();
}

void FtpProgramRepository::shutdown() {
  if ( netUp_ ) net_.stop();
  netUp_ = false;
}

void FtpProgramRepository::describe( const char *dir, const char *rel, char *out ) {
  joinRemote( out, config_.root, dir );
  if ( *rel == 0 ) return;
  char *d = out + strlen( out );
  *d++ = '/';
  for ( ; *rel; rel++ ) *d++ = ( *rel == '\\' ) ? '/' : *rel;
  *d = 0;
}

int FtpProgramRepository::listPrograms( NameList &names ) {
  int count = ftp_.list( config_.root, names.buffer(), names.size() );
  names.setCount( count < 0 ? 0 : count );
  return count;
}

RemoteProgramRepository::Fetch FtpProgramRepository::readText( const char *path, char *buf, unsigned size ) {
  MemorySink sink( buf, size );
  int code = ftp_.retrieve( path, sink, NULL, NULL );
  if ( code > 0 ) return Missing;
  return code == 0 ? Fetched : Failed;
}

RemoteProgramRepository::Fetch FtpProgramRepository::readInfo( const char *dir, char *buf, unsigned size ) {
  char path[160];
  describe( dir, InfoFile, path );
  reportf( progress_, "Reading %s", path );
  return readText( path, buf, size );
}

RemoteProgramRepository::Fetch FtpProgramRepository::readManifest( const char *dir, char *buf, unsigned size ) {
  char path[160];
  describe( dir, ManifestFile, path );
  return readText( path, buf, size );
}

int FtpProgramRepository::listFolder( const char *dir, const char *rel, NameList &names ) {
  char path[160];
  describe( dir, rel, path );
  int count = ftp_.list( path, names.buffer(), names.size() );
  names.setCount( count < 0 ? 0 : count );
  return count;
}

int FtpProgramRepository::isFolder( const char *dir, const char *rel ) {
  char path[160];
  describe( dir, rel, path );
  int code = ftp_.command( "CWD %s", path );
  if ( code < 0 ) return -1;
  return code == 250 ? 1 : 0;
}

int FtpProgramRepository::fileSize( const char *dir, const char *rel, unsigned long &size ) {
  char path[160];
  describe( dir, rel, path );
  int code = ftp_.command( "SIZE %s", path );
  if ( code < 0 ) return -1;
  if ( code != 213 ) return 0;
  size = strtoul( ftp_.reply() + 4, NULL, 10 );
  return 1;
}

bool FtpProgramRepository::download( const char *dir, const char *rel, ByteSink &sink, const char *label ) {
  char path[160];
  describe( dir, rel, path );
  int code = ftp_.retrieve( path, sink, label, this );
  if ( code > 0 ) error_.set( "Cannot download %s: %s", path, ftp_.reply() );
  return code == 0;
}

void FtpProgramRepository::transferred( const char *label, unsigned long bytes ) {
  reportf( progress_, "%s  %lu bytes", label, bytes );
}
