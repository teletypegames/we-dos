/*
   The command line: LIST, INSTALL folder, REMOVE folder. The methods return the exit
   code (0 = done, 1 = failed).
*/

#ifndef DOSINST_CONTROLLER_CLI_CONTROLLER_H
#define DOSINST_CONTROLLER_CLI_CONTROLLER_H

class CatalogService;
class CliView;
class Error;
class InstallService;
class ProgramList;
class RemoveService;
struct BuildProfile;

class CliController {
public:
  CliController( CatalogService &catalog, InstallService &installer, RemoveService &remover, ProgramList &programs,
                 CliView &view, const BuildProfile &profile, Error &error );
  int list();
  int install( const char *dir );
  int remove( const char *dir );
  int usage( int exitCode );

private:
  CatalogService &catalog_;
  InstallService &installer_;
  RemoveService &remover_;
  ProgramList &programs_;
  CliView &view_;
  const BuildProfile &profile_;
  Error &error_;
};

#endif
