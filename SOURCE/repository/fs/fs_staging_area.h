#ifndef WEDOS_REPOSITORY_FS_STAGING_AREA_H
#define WEDOS_REPOSITORY_FS_STAGING_AREA_H

#include "../staging_area.h"
#include "../../lib/doslib/net/file_sink.h"

class Error;
class FileSystem;

/* <parent>\_DINEW for the program in <parent>\<folder>. */
class FsStagingArea : public StagingArea {
public:
  FsStagingArea( FileSystem &fs, Error &error );
  bool prepare( const char *target );
  void abandon();
  void discard();
  bool makeFolder( const char *rel );
  FileSink *openFile( const char *rel );
  bool closeFile( const char *rel, bool complete );
  bool hasFile( const char *rel );
  bool beginInstallList();
  void addToInstallList( const char *rel );
  void endInstallList();
  bool readInstallList( char *buf, unsigned size );
  bool commit( LockedFileHandler &locked );

private:
  void path( const char *rel, char *out ) const;
  bool moveTree( const char *src, const char *dst, bool top, LockedFileHandler &locked );
  bool moveFile( const char *from, const char *to, LockedFileHandler &locked );

  friend class TreeMover;

  FileSystem &fs_;
  Error &error_;
  FileSink file_;
  int list_;
  char target_[128];
  char temp_[128];
};

#endif
