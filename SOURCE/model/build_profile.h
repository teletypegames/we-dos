/*
   What differs between the DOS and the Win32 build of WEDOS: the PLATFORM= values it
   installs, its own folder in the store (which it installs into its own folder), the
   other build's folder (which it does not list), and the name in its title.
*/

#ifndef WEDOS_MODEL_BUILD_PROFILE_H
#define WEDOS_MODEL_BUILD_PROFILE_H

struct BuildProfile {
  const char *platform; /* "DOS" or "WIN32" */
  const char *selfFolder;
  const char *otherFolder;
  const char *version;
  bool runsDosPrograms;     /* besides its own platform's */
  const char *title;        /* "WEDOS Store" */
  const char *formerFolder; /* the folder of WEDOS's former name, DOSINST; NULL: none */

  /* Whether a program with this PLATFORM= value runs here (empty: everywhere). */
  bool accepts( const char *programPlatform ) const;
  bool isSelf( const char *dir ) const;
  bool isOther( const char *dir ) const;
};

#endif
