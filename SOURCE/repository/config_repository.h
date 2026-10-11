#ifndef DOSINST_REPOSITORY_CONFIG_REPOSITORY_H
#define DOSINST_REPOSITORY_CONFIG_REPOSITORY_H

struct Config;

class ConfigRepository {
public:
  /* false when there is no usable configuration (the Error says why) */
  virtual bool load( Config &config ) = 0;
};

#endif
