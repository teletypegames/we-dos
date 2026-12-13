#include <string.h>

#include "fs_staging_area.h"
#include "../../lib/doslib/core/error.h"
#include "../../lib/doslib/core/str.h"
#include "../../lib/doslib/platform/file_system.h"
#include "../../model/install_list.h"
#include "../../model/program.h"

static const char *const TempFolder = "_DINEW";

FsStagingArea::FsStagingArea( FileSystem &fs, Error &error ) : fs_( fs ), error_( error ), file_( fs ), list_( -1 ) {
  target_[0] = temp_[0] = 0;
}

void FsStagingArea::path( const char *rel, char *out ) const {
  if ( *rel ) joinLocal( out, temp_, rel );
  else strcpy( out, temp_ );
}

bool FsStagingArea::prepare( const char *target ) {
  copyStr( target_, target, sizeof( target_ ) );
  strcpy( temp_, target );
  char *slash = strrchr( temp_, '\\' );
  if ( slash == NULL ) {
    error_.set( "Bad folder %s", target );
    return false;
  }
  slash[1] = 0;
  strcat( temp_, TempFolder );
  if ( fs_.exists( temp_ ) ) removeTree( fs_, temp_, error_ );
  if ( !makeFolders( fs_, temp_ ) ) {
    error_.set( "Cannot create %s", temp_ );
    return false;
  }
  return true;
}

void FsStagingArea::abandon() {
  fs_.removeFolder( temp_ );
}

void FsStagingArea::discard() {
  ErrorKeeper keep( error_ );
  removeTree( fs_, temp_, error_ );
}

bool FsStagingArea::makeFolder( const char *rel ) {
  char folder[160];
  path( rel, folder );
  if ( makeFolders( fs_, folder ) ) return true;
  error_.set( "Cannot create %s", folder );
  return false;
}

FileSink *FsStagingArea::openFile( const char *rel ) {
  char file[160];
  path( rel, file );
  fs_.makeWritable( file );
  if ( file_.open( file ) ) return &file_;
  error_.set( "Cannot write %s", file );
  return NULL;
}

bool FsStagingArea::closeFile( const char *rel, bool complete ) {
  char file[160];
  path( rel, file );
  if ( !file_.close() && complete ) {
    error_.set( "Cannot write %s (disk full?)", file );
    complete = false;
  }
  if ( !complete ) fs_.remove( file );
  return complete;
}

bool FsStagingArea::hasFile( const char *rel ) {
  char file[160];
  path( rel, file );
  return fs_.exists( file );
}

bool FsStagingArea::beginInstallList() {
  char file[160];
  path( InstallListFile, file );
  list_ = fs_.create( file );
  if ( list_ >= 0 ) return true;
  error_.set( "Cannot write %s", file );
  return false;
}

void FsStagingArea::addToInstallList( const char *rel ) {
  fs_.write( list_, rel, strlen( rel ) );
  fs_.write( list_, "\r\n", 2 );
}

void FsStagingArea::endInstallList() {
  if ( list_ >= 0 ) fs_.close( list_ );
  list_ = -1;
}

bool FsStagingArea::readInstallList( char *buf, unsigned size ) {
  char file[160];
  path( InstallListFile, file );
  return readText( fs_, file, buf, size ) >= 0;
}

bool FsStagingArea::moveFile( const char *from, const char *to, LockedFileHandler &locked ) {
  fs_.makeWritable( to );
  fs_.remove( to );
  if ( fs_.rename( from, to ) || locked.replaceLater( from, to ) ) return true;
  error_.set( "Cannot move %s", to );
  return false;
}

class TreeMover : public DirVisitor {
public:
  TreeMover( FsStagingArea &area, const char *src, const char *dst, bool top, LockedFileHandler &locked )
    : area_( area ), src_( src ), dst_( dst ), top_( top ), locked_( locked ), ok_( true ) {}

  bool visit( const DirEntry &entry ) {
    if ( entry.name[0] == '.' || ( top_ && cmpi( entry.name, InfoFile ) == 0 ) ) return true;
    char from[128], to[128];
    joinLocal( from, src_, entry.name );
    joinLocal( to, dst_, entry.name );
    if ( entry.isFolder() ) ok_ = area_.moveTree( from, to, false, locked_ );
    else ok_ = area_.moveFile( from, to, locked_ );
    return ok_;
  }

  bool ok() const { return ok_; }

private:
  FsStagingArea &area_;
  const char *src_;
  const char *dst_;
  bool top_;
  LockedFileHandler &locked_;
  bool ok_;
};

bool FsStagingArea::moveTree( const char *src, const char *dst, bool top, LockedFileHandler &locked ) {
  char pattern[128];
  if ( !makeFolders( fs_, dst ) ) {
    error_.set( "Cannot create %s", dst );
    return false;
  }
  joinLocal( pattern, src, "*.*" );
  TreeMover mover( *this, src, dst, top, locked );
  fs_.list( pattern, AttrFolder | AttrHidden | AttrSystem | AttrReadOnly, mover );
  return mover.ok();
}

bool FsStagingArea::commit( LockedFileHandler &locked ) {
  if ( !moveTree( temp_, target_, true, locked ) ) return false;
  char from[160], to[160];
  joinLocal( from, temp_, InfoFile );
  joinLocal( to, target_, InfoFile );
  fs_.makeWritable( to );
  fs_.remove( to );
  if ( fs_.rename( from, to ) ) return true;
  error_.set( "Cannot move %s", to );
  return false;
}
