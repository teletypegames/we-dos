#ifndef WEDOS_REPOSITORY_INI_CONFIG_REPOSITORY_H
#define WEDOS_REPOSITORY_INI_CONFIG_REPOSITORY_H

#include "../config_repository.h"

class Error;
class FileSystem;

/* WEDOS.CFG in the folder of the executable. Where it is missing, the DOSINST.CFG of
   the former name's folder beside it (formerFolder) is copied in as WEDOS.CFG. */
class IniConfigRepository : public ConfigRepository {
public:
  IniConfigRepository( FileSystem &fs, const char *selfDir, const char *formerFolder, Error &error );
  bool load( Config &config );

private:
  bool adoptFormer( const char *path, char *text, unsigned size );

  FileSystem &fs_;
  const char *selfDir_;
  const char *formerFolder_;
  Error &error_;
};

#endif
