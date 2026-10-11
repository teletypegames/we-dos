#ifndef DOSINST_REPOSITORY_INI_CONFIG_REPOSITORY_H
#define DOSINST_REPOSITORY_INI_CONFIG_REPOSITORY_H

#include "../config_repository.h"

class Error;
class FileSystem;

/* DOSINST.CFG in the folder of the executable. */
class IniConfigRepository : public ConfigRepository {
public:
  IniConfigRepository( FileSystem &fs, const char *selfDir, Error &error );
  bool load( Config &config );

private:
  FileSystem &fs_;
  const char *selfDir_;
  Error &error_;
};

#endif
