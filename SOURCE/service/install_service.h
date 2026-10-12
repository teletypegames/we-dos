/*
   Installs or updates a program: downloads its folder into the staging area and checks
   every file (CRC-32 and size from FILES.LST, or the size the server tells), and only
   then moves the files into place, INFO.INI last. The files of the old INSTALL.LST that
   the new one does not have are deleted; everything else in the folder stays. DOSINST's
   own folder in the store updates DOSINST itself, without its DOSINST.CFG.
*/

#ifndef DOSINST_SERVICE_INSTALL_SERVICE_H
#define DOSINST_SERVICE_INSTALL_SERVICE_H

#include <stdint.h>

#include "../repository/staging_area.h"

class CatalogService;
class Error;
class InstalledProgramRepository;
class Manifest;
class Progress;
class RemoteProgramRepository;
class SelfUpdater;
struct BuildProfile;
struct Program;

class InstallService : private LockedFileHandler {
public:
  InstallService( RemoteProgramRepository &remote, InstalledProgramRepository &installed, StagingArea &staging,
                  SelfUpdater &updater, CatalogService &catalog, const BuildProfile &profile, Progress &progress,
                  Error &error );
  bool install( Program &program );
  /* The folder the program is (or would be) installed in. */
  void locate( const char *dir, char *out );

private:
  bool download();
  bool copyFolder( const char *rel, int depth );
  bool copyEntry( const char *rel, const char *name, int depth );
  bool copyFile( const char *rel );
  bool validateDownload( const char *label, const FileSink &file, uint32_t wantCrc, uint32_t wantSize, bool haveCrc,
                         bool haveSize );
  bool expectedSize( const char *rel, uint32_t &crc, uint32_t &size, bool &haveCrc, bool &haveSize );
  bool isSkipped( const char *name, int depth ) const;
  bool replace();
  void removeStale( const char *oldList, const char *newList );
  bool replaceLater( const char *from, const char *to );

  RemoteProgramRepository &remote_;
  InstalledProgramRepository &installed_;
  StagingArea &staging_;
  SelfUpdater &updater_;
  CatalogService &catalog_;
  const BuildProfile &profile_;
  Progress &progress_;
  Error &error_;
  const char *dir_;
  const Manifest *manifest_;
};

#endif
