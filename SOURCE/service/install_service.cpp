#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "catalog_service.h"
#include "install_service.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/core/name_list.h"
#include "../lib/doslib/core/progress.h"
#include "../lib/doslib/core/str.h"
#include "../lib/doslib/net/file_sink.h"
#include "../model/build_profile.h"
#include "../model/config.h"
#include "../model/game_metadata.h"
#include "../model/install_list.h"
#include "../model/manifest.h"
#include "../model/program.h"
#include "../platform/self_updater.h"
#include "../repository/installed_program_repository.h"
#include "../repository/remote_program_repository.h"

static const int MaxDepth = 8;
static const unsigned ListSize = 8192;

InstallService::InstallService( RemoteProgramRepository &remote, InstalledProgramRepository &installed,
                                StagingArea &staging, SelfUpdater &updater, CatalogService &catalog,
                                const BuildProfile &profile, Progress &progress, Error &error )
  : remote_( remote ), installed_( installed ), staging_( staging ), updater_( updater ), catalog_( catalog ),
    profile_( profile ), progress_( progress ), error_( error ), dir_( NULL ), manifest_( NULL ) {}

void InstallService::locate( const char *dir, char *out ) {
  installed_.locate( dir, out );
}

bool InstallService::install( Program &program ) {
  char target[128];
  error_.clear();
  dir_ = program.dir;
  installed_.locate( dir_, target );
  if ( !staging_.prepare( target ) ) return false;
  if ( !remote_.connect() ) {
    staging_.abandon();
    return false;
  }
  bool ok = download();
  remote_.disconnect();
  if ( ok && !staging_.hasFile( InfoFile ) ) {
    error_.set( "No INFO.INI in %s on the server", dir_ );
    ok = false;
  }
  if ( !ok ) {
    staging_.discard();
    return false;
  }
  reportf( progress_, "Installing %s", dir_ );
  ok = replace();
  if ( ok && !profile_.isSelf( dir_ ) ) ok = writeGameMetadata();
  catalog_.refreshInstalled( program );
  return ok;
}

bool InstallService::download() {
  char *text = (char *)malloc( Manifest::Size );
  if ( text == NULL ) {
    error_.set( "Not enough memory" );
    return false;
  }
  RemoteProgramRepository::Fetch fetch = remote_.readManifest( dir_, text, Manifest::Size );
  bool ok = fetch != RemoteProgramRepository::Failed && staging_.beginInstallList();
  if ( ok ) {
    Manifest manifest( fetch == RemoteProgramRepository::Fetched ? text : NULL );
    manifest_ = &manifest;
    ok = copyFolder( "", 0 );
    manifest_ = NULL;
    staging_.endInstallList();
  }
  free( text );
  return ok;
}

bool InstallService::isSkipped( const char *name, int depth ) const {
  if ( depth > 0 ) return false;
  return cmpi( name, ManifestFile ) == 0 || cmpi( name, InstallListFile ) == 0 ||
         ( profile_.isSelf( dir_ ) && cmpi( name, ConfigFile ) == 0 );
}

bool InstallService::copyFolder( const char *rel, int depth ) {
  char where[160];
  if ( depth > MaxDepth ) {
    remote_.describe( dir_, rel, where );
    error_.set( "Folders nested too deep: %s", where );
    return false;
  }
  if ( !staging_.makeFolder( rel ) ) return false;
  char *buf = (char *)malloc( ListSize );
  if ( buf == NULL ) {
    error_.set( "Not enough memory" );
    return false;
  }
  NameList names( buf, ListSize );
  bool ok = remote_.listFolder( dir_, rel, names ) >= 0;
  for ( const char *name = names.first(); ok && name; name = names.next( name ) ) {
    if ( !isSkipped( name, depth ) ) ok = copyEntry( rel, name, depth );
  }
  free( buf );
  return ok;
}

bool InstallService::copyEntry( const char *rel, const char *name, int depth ) {
  char child[128];
  if ( !isDosName( name ) ) {
    remote_.describe( dir_, rel, child );
    error_.set( "Not a DOS file name: %s/%s", child, name );
    return false;
  }
  if ( *rel ) joinLocal( child, rel, name );
  else strcpy( child, name );
  int folder = remote_.isFolder( dir_, child );
  if ( folder < 0 ) return false;
  return folder ? copyFolder( child, depth + 1 ) : copyFile( child );
}

bool InstallService::expectedSize( const char *rel, uint32_t &crc, uint32_t &size, bool &haveCrc, bool &haveSize ) {
  haveCrc = haveSize = manifest_->find( rel, crc, size );
  if ( haveSize ) return true;
  unsigned long told;
  int known = remote_.fileSize( dir_, rel, told );
  if ( known < 0 ) return false;
  if ( known ) {
    size = told;
    haveSize = true;
  }
  return true;
}

bool InstallService::validateDownload( const char *label, const FileSink &file, uint32_t wantCrc, uint32_t wantSize,
                                       bool haveCrc, bool haveSize ) {
  if ( haveSize && file.size() != wantSize ) {
    error_.set( "%s: got %lu bytes instead of %lu", label, (unsigned long)file.size(), (unsigned long)wantSize );
    return false;
  }
  if ( haveCrc && file.crc() != wantCrc ) {
    error_.set( "%s: bad checksum", label );
    return false;
  }
  return true;
}

bool InstallService::copyFile( const char *rel ) {
  uint32_t wantCrc = 0, wantSize = 0;
  bool haveCrc, haveSize;
  if ( !expectedSize( rel, wantCrc, wantSize, haveCrc, haveSize ) ) return false;
  char label[80];
  joinLocal( label, dir_, rel );
  FileSink *file = staging_.openFile( rel );
  if ( file == NULL ) return false;
  progress_.report( label );
  bool ok = remote_.download( dir_, rel, *file, label );
  if ( !staging_.closeFile( rel, ok ) ) return false;
  if ( !validateDownload( label, *file, wantCrc, wantSize, haveCrc, haveSize ) ) return false;
  staging_.addToInstallList( rel );
  return true;
}

bool InstallService::replace() {
  char *oldList = (char *)malloc( InstallList::Size );
  char *newList = (char *)malloc( InstallList::Size );
  bool haveOld = oldList && installed_.readInstallList( dir_, oldList, InstallList::Size );
  bool haveNew = newList && staging_.readInstallList( newList, InstallList::Size );
  bool ok = staging_.commit( *this );
  if ( ok && haveOld && haveNew ) removeStale( oldList, newList );
  free( oldList );
  free( newList );
  if ( ok ) staging_.discard();
  return ok;
}

bool InstallService::writeGameMetadata() {
  enum { InfoSize = 1024, MarkSize = sizeof( GameMetadataMark ) + 4 };
  char *buf = (char *)malloc( InfoSize + GameMetadata::Size + MarkSize );
  if ( buf == NULL ) {
    error_.set( "Not enough memory" );
    return false;
  }
  char *info = buf, *text = buf + InfoSize, *current = text + GameMetadata::Size;
  bool ok = true;
  bool exists = installed_.readGameMetadata( dir_, current, MarkSize );
  if ( GameMetadata::isReplaceable( exists ? current : NULL ) && installed_.readInfo( dir_, info, InfoSize ) ) {
    unsigned length = GameMetadata::fromInfo( info, text );
    ok = installed_.writeGameMetadata( dir_, text, length );
  }
  free( buf );
  return ok;
}

void InstallService::removeStale( const char *oldList, const char *newList ) {
  InstallList before( oldList ), after( newList );
  char rel[InstallList::PathSize];
  while ( before.nextMissingFrom( after, rel ) ) installed_.removeFile( dir_, rel );
}

bool InstallService::replaceLater( const char *from, const char *to ) {
  char exe[160], name[16];
  installed_.locate( profile_.selfFolder, exe );
  snprintf( name, sizeof( name ), "%s.EXE", profile_.selfFolder );
  joinLocal( exe, exe, name );
  return samePath( to, exe ) && updater_.replaceLater( from, to );
}
