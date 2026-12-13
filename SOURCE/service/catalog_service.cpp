#include <string.h>

#include "catalog_service.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/core/name_list.h"
#include "../lib/doslib/core/str.h"
#include "../model/build_profile.h"
#include "../model/program_list.h"
#include "../repository/installed_program_repository.h"
#include "../repository/remote_program_repository.h"

CatalogService::CatalogService( RemoteProgramRepository &remote, InstalledProgramRepository &installed,
                                const BuildProfile &profile, ProgramList &programs, Error &error )
  : remote_( remote ), installed_( installed ), profile_( profile ), programs_( programs ), error_( error ) {}

bool CatalogService::load() {
  programs_.clear();
  error_.clear();
  bool ok = remote_.connect();
  if ( ok ) {
    ok = loadStore();
    remote_.disconnect();
  }
  addInstalledOnly();
  programs_.sortByTitle();
  return ok;
}

static bool isProgramFolder( const char *name ) {
  return isDosName( name ) && strchr( name, '.' ) == NULL;
}

bool CatalogService::loadStore() {
  NameList names( names_, sizeof( names_ ) );
  bool ok = remote_.listPrograms( names ) >= 0;
  for ( const char *name = names.first(); name && !programs_.isFull(); name = names.next( name ) ) {
    if ( !isProgramFolder( name ) || profile_.isOther( name ) ) continue;
    RemoteProgramRepository::Fetch fetch = remote_.readInfo( name, ini_, sizeof( ini_ ) );
    if ( fetch == RemoteProgramRepository::Missing ) continue;
    if ( fetch == RemoteProgramRepository::Failed ) return false;
    Program *p = programs_.add();
    if ( p == NULL ) break;
    p->setDir( name );
    upcaseStr( p->dir );
    p->readServerInfo( ini_ );
    if ( !profile_.accepts( p->platform ) ) {
      programs_.dropLast();
      continue;
    }
    if ( p->name[0] == 0 ) strcpy( p->name, p->dir );
    p->onServer = true;
    refreshInstalled( *p );
  }
  return ok;
}

void CatalogService::addInstalledOnly() {
  NameList names( names_, sizeof( names_ ) );
  installed_.listInstalled( names, ProgramList::Capacity );
  for ( const char *name = names.first(); name && !programs_.isFull(); name = names.next( name ) ) {
    if ( programs_.find( name ) ) continue;
    Program *p = programs_.add();
    if ( p == NULL ) break;
    p->setDir( name );
    refreshInstalled( *p );
  }
}

void CatalogService::refreshInstalled( Program &program ) {
  program.local[0] = 0;
  if ( installed_.readInfo( program.dir, ini_, sizeof( ini_ ) ) ) {
    program.readInstalledInfo( ini_ );
    if ( program.local[0] == 0 ) strcpy( program.local, "?" );
  }
  else if ( profile_.isSelf( program.dir ) ) copyStr( program.local, profile_.version, sizeof( program.local ) );
}
