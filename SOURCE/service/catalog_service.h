/*
   The program list: the store's programs that run here, with their installed versions,
   and the programs installed in DEST that the store no longer has.
*/

#ifndef DOSINST_SERVICE_CATALOG_SERVICE_H
#define DOSINST_SERVICE_CATALOG_SERVICE_H

class Error;
class InstalledProgramRepository;
class ProgramList;
class Progress;
class RemoteProgramRepository;
struct BuildProfile;
struct Program;

class CatalogService {
public:
  CatalogService( RemoteProgramRepository &remote, InstalledProgramRepository &installed, const BuildProfile &profile,
                  ProgramList &programs, Error &error );
  /* false when the store could not be read completely (the list has what was read). */
  bool load();
  /* The installed version of the program, again. */
  void refreshInstalled( Program &program );

private:
  bool loadStore();
  void addInstalledOnly();

  RemoteProgramRepository &remote_;
  InstalledProgramRepository &installed_;
  const BuildProfile &profile_;
  ProgramList &programs_;
  Error &error_;
  char names_[8192];
  char ini_[2048];
};

#endif
