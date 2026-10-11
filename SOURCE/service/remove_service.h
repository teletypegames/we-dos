#ifndef DOSINST_SERVICE_REMOVE_SERVICE_H
#define DOSINST_SERVICE_REMOVE_SERVICE_H

class Error;
class InstalledProgramRepository;
struct BuildProfile;
struct Program;

/* Removes an installed program's folder; DOSINST does not remove itself. */
class RemoveService {
public:
  RemoveService( InstalledProgramRepository &installed, const BuildProfile &profile, Error &error );
  bool remove( Program &program );

private:
  InstalledProgramRepository &installed_;
  const BuildProfile &profile_;
  Error &error_;
};

#endif
