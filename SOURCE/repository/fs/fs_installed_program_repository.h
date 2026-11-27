#ifndef WEDOS_REPOSITORY_FS_INSTALLED_PROGRAM_REPOSITORY_H
#define WEDOS_REPOSITORY_FS_INSTALLED_PROGRAM_REPOSITORY_H

#include "../installed_program_repository.h"

class Error;
class FileSystem;
struct BuildProfile;

class FsInstalledProgramRepository : public InstalledProgramRepository {
public:
  FsInstalledProgramRepository( FileSystem &fs, const char *dest, const char *selfDir, const BuildProfile &profile,
                                Error &error );
  void locate( const char *dir, char *out );
  bool isInstalled( const char *dir );
  bool readInfo( const char *dir, char *buf, unsigned size );
  void listInstalled( NameList &names, int max );
  bool readInstallList( const char *dir, char *buf, unsigned size );
  bool readGameMetadata( const char *dir, char *buf, unsigned size );
  bool writeGameMetadata( const char *dir, const char *text, unsigned length );
  void removeFile( const char *dir, const char *rel );
  bool remove( const char *dir );

private:
  bool readFrom( const char *dir, const char *file, char *buf, unsigned size );

  FileSystem &fs_;
  const char *dest_;
  const char *selfDir_;
  const BuildProfile &profile_;
  Error &error_;
};

#endif
