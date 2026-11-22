#ifndef WEDOS_SERVICE_REMOVE_SERVICE_H
#define WEDOS_SERVICE_REMOVE_SERVICE_H

class Error;
class InstalledProgramRepository;
struct BuildProfile;
struct Program;

/* Removes an installed program's folder; WEDOS does not remove itself. */
class RemoveService {
public:
  RemoveService( InstalledProgramRepository &installed, const BuildProfile &profile, Error &error );
  bool remove( Program &program );
  /* The folder of the former name (DOSINST) in DEST, once WEDOS has taken over. */
  void removeFormer();

private:
  InstalledProgramRepository &installed_;
  const BuildProfile &profile_;
  Error &error_;
};

#endif
