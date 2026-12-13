#include "build_profile.h"
#include "../lib/doslib/core/str.h"

bool BuildProfile::accepts( const char *programPlatform ) const {
  if ( *programPlatform == 0 || cmpi( programPlatform, platform ) == 0 ) return true;
  return runsDosPrograms && cmpi( programPlatform, "DOS" ) == 0;
}

bool BuildProfile::isSelf( const char *dir ) const {
  return cmpi( dir, selfFolder ) == 0;
}

bool BuildProfile::isOther( const char *dir ) const {
  return cmpi( dir, otherFolder ) == 0;
}
