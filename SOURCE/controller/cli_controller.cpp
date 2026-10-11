#include <stddef.h>

#include "cli_controller.h"
#include "../model/program_list.h"
#include "../service/catalog_service.h"
#include "../service/install_service.h"
#include "../service/remove_service.h"
#include "../view/cli_view.h"

CliController::CliController( CatalogService &catalog, InstallService &installer, RemoveService &remover,
                              ProgramList &programs, CliView &view, const BuildProfile &profile, Error &error )
  : catalog_( catalog ), installer_( installer ), remover_( remover ), programs_( programs ), view_( view ),
    profile_( profile ), error_( error ) {}

int CliController::list() {
  bool ok = catalog_.load();
  if ( !ok ) view_.printError( error_ );
  view_.printList( programs_ );
  return ok ? 0 : 1;
}

int CliController::install( const char *dir ) {
  if ( !catalog_.load() ) {
    view_.printError( error_ );
    return 1;
  }
  Program *p = programs_.find( dir );
  if ( p == NULL || !p->onServer ) {
    view_.printNotInStore( dir );
    return 1;
  }
  if ( !installer_.install( *p ) ) {
    view_.printError( error_ );
    return 1;
  }
  char where[128];
  installer_.locate( p->dir, where );
  view_.printInstalled( *p, where );
  return 0;
}

int CliController::remove( const char *dir ) {
  Program p;
  p.clear();
  p.setDir( dir );
  if ( !remover_.remove( p ) ) {
    view_.printError( error_ );
    return 1;
  }
  char where[128];
  installer_.locate( dir, where );
  view_.printRemoved( where );
  return 0;
}

int CliController::usage( int exitCode ) {
  view_.printUsage( profile_ );
  return exitCode;
}
