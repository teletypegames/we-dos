#ifndef WEDOS_REPOSITORY_FTP_PROGRAM_REPOSITORY_H
#define WEDOS_REPOSITORY_FTP_PROGRAM_REPOSITORY_H

#include "../remote_program_repository.h"
#include "../../lib/doslib/net/ftp_client.h"

class Clock;
class Error;
class Network;
class Progress;
struct Config;

/* The store as an FTP folder (Config: server, port, login, PATH). */
class FtpProgramRepository : public RemoteProgramRepository, private TransferObserver {
public:
  FtpProgramRepository( Network &net, Clock &clock, const Config &config, Progress &progress, Error &error );
  bool connect();
  void disconnect();
  void shutdown();
  int listPrograms( NameList &names );
  Fetch readInfo( const char *dir, char *buf, unsigned size );
  Fetch readManifest( const char *dir, char *buf, unsigned size );
  int listFolder( const char *dir, const char *rel, NameList &names );
  int isFolder( const char *dir, const char *rel );
  int fileSize( const char *dir, const char *rel, unsigned long &size );
  bool download( const char *dir, const char *rel, ByteSink &sink, const char *label );
  void describe( const char *dir, const char *rel, char *out );

private:
  bool startNetwork();
  Fetch readText( const char *path, char *buf, unsigned size );
  void transferred( const char *label, unsigned long bytes );

  Network &net_;
  const Config &config_;
  Progress &progress_;
  Error &error_;
  FtpClient ftp_;
  bool netUp_;
  unsigned char ip_[4];
};

#endif
