#include "remove_service.h"
#include "../lib/core/error.h"
#include "../lib/core/str.h"
#include "../model/build_profile.h"
#include "../model/program.h"
#include "../repository/installed_program_repository.h"

RemoveService::RemoveService( InstalledProgramRepository &installed, const BuildProfile &profile, Error &error )
  : installed_( installed ), profile_( profile ), error_( error ) {}

bool RemoveService::remove( Program &program ) {
  error_.clear();
  if ( profile_.isSelf( program.dir ) ) {
    error_.set( "DOSINST does not remove itself" );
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
