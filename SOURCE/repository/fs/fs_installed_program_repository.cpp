#include <string.h>

#include "fs_installed_program_repository.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/core/name_list.h"
#include "../../lib/doslib/core/str.h"
#include "../../lib/doslib/platform/file_system.h"
#include "../../model/build_profile.h"
#include "../../model/game_metadata.h"
#include "../../model/install_list.h"
#include "../../model/program.h"

FsInstalledProgramRepository::FsInstalledProgramRepository( FileSystem &fs, const char *dest, const char *selfDir,
                                                            const BuildProfile &profile, Error &error )
  : fs_( fs ), dest_( dest ), selfDir_( selfDir ), profile_( profile ), error_( error ) {}

void FsInstalledProgramRepository::locate( const char *dir, char *out ) {
  if ( profile_.isSelf( dir ) ) strcpy( out, selfDir_ );
  else joinLocal( out, dest_, dir );
}

bool FsInstalledProgramRepository::readFrom( const char *dir, const char *file, char *buf, unsigned size ) {
  char path[160];
  locate( dir, path );
  joinLocal( path, path, file );
  return readText( fs_, path, buf, size ) >= 0;
}

bool FsInstalledProgramRepository::isInstalled( const char *dir ) {
  char path[160];
  locate( dir, path );
  joinLocal( path, path, InfoFile );
  return fs_.exists( path );
}

bool FsInstalledProgramRepository::readInfo( const char *dir, char *buf, unsigned size ) {
  return readFrom( dir, InfoFile, buf, size );
}

bool FsInstalledProgramRepository::readInstallList( const char *dir, char *buf, unsigned size ) {
  return readFrom( dir, InstallListFile, buf, size );
}

bool FsInstalledProgramRepository::readGameMetadata( const char *dir, char *buf, unsigned size ) {
  return readFrom( dir, GameMetadataFile, buf, size );
}

bool FsInstalledProgramRepository::writeGameMetadata( const char *dir, const char *text, unsigned length ) {
  char path[160];
  locate( dir, path );
  joinLocal( path, path, GameMetadataFile );
  fs_.makeWritable( path );
  if ( writeFile( fs_, path, text, length ) ) return true;
  error_.set( "Cannot write %s", path );
  return false;
}

class InstalledFolders : public DirVisitor {
public:
  InstalledFolders( FileSystem &fs, const char *dest, NameList &names, int max )
    : fs_( fs ), dest_( dest ), names_( names ), max_( max ) {}

  bool visit( const DirEntry &entry ) {
    if ( names_.count() >= max_ ) return false;
    if ( !entry.isFolder() || entry.name[0] == '.' ) return true;
    char ini[160];
    joinLocal( ini, dest_, entry.name );
    joinLocal( ini, ini, InfoFile );
    if ( fs_.exists( ini ) ) names_.add( entry.name );
    return true;
  }

private:
  FileSystem &fs_;
  const char *dest_;
  NameList &names_;
  int max_;
};

void FsInstalledProgramRepository::listInstalled( NameList &names, int max ) {
  char pattern[160];
  joinLocal( pattern, dest_, "*.*" );
  InstalledFolders folders( fs_, dest_, names, max );
  fs_.list( pattern, AttrFolder, folders );
}

void FsInstalledProgramRepository::removeFile( const char *dir, const char *rel ) {
  char target[160], path[160];
  locate( dir, target );
  joinLocal( path, target, rel );
  fs_.makeWritable( path );
  fs_.remove( path );
  char *slash;
  while ( ( slash = strrchr( path, '\\' ) ) != NULL && strlen( path ) > strlen( target ) ) {
    *slash = 0;
    if ( strlen( path ) <= strlen( target ) || !fs_.removeFolder( path ) ) break;
  }
}

bool FsInstalledProgramRepository::remove( const char *dir ) {
  char path[160];
  locate( dir, path );
  return removeTree( fs_, path, error_ );
}
