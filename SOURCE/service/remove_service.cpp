#include <stddef.h>

#include "remove_service.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/core/str.h"
#include "../model/build_profile.h"
#include "../model/program.h"
#include "../repository/installed_program_repository.h"

RemoveService::RemoveService( InstalledProgramRepository &installed, const BuildProfile &profile, Error &error )
  : installed_( installed ), profile_( profile ), error_( error ) {}

bool RemoveService::remove( Program &program ) {
  error_.clear();
  if ( profile_.isSelf( program.dir ) ) {
    error_.set( "WEDOS does not remove itself" );
    return false;
  }
  if ( !isDosName( program.dir ) || !installed_.isInstalled( program.dir ) ) {
    error_.set( "%s is not installed", program.dir );
    return false;
  }
  bool ok = installed_.remove( program.dir );
  program.local[0] = 0;
  return ok;
}

void RemoveService::removeFormer() {
  if ( profile_.formerFolder == NULL || !installed_.isInstalled( profile_.formerFolder ) ) return;
  installed_.remove( profile_.formerFolder );
  error_.clear();
}
