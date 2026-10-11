/*
   The store on the server: a folder per program. A program's files are named by the
   program's folder and a path inside it (rel, with '\' between the folders, "" for the
   program's folder itself). Failures go into the Error.
*/

#ifndef DOSINST_REPOSITORY_REMOTE_PROGRAM_REPOSITORY_H
#define DOSINST_REPOSITORY_REMOTE_PROGRAM_REPOSITORY_H

class ByteSink;
class NameList;

class RemoteProgramRepository {
public:
  enum Fetch { Fetched, Missing, Failed };

  /* A session with the server (the network starts with the first one). */
  virtual bool connect() = 0;
  virtual void disconnect() = 0;
  /* Stops the network at the end of the program. */
  virtual void shutdown() = 0;

  /* The names in the store's folder: the count, or -1. */
  virtual int listPrograms( NameList &names ) = 0;
  /* A program's INFO.INI and FILES.LST, terminated. */
  virtual Fetch readInfo( const char *dir, char *buf, unsigned size ) = 0;
  virtual Fetch readManifest( const char *dir, char *buf, unsigned size ) = 0;
  /* The names in a folder of the program: the count, or -1. */
  virtual int listFolder( const char *dir, const char *rel, NameList &names ) = 0;
  /* 1 for a folder, 0 for a file, -1 on an error. */
  virtual int isFolder( const char *dir, const char *rel ) = 0;
  /* 1 when the server told the size, 0 when it did not, -1 on an error. */
  virtual int fileSize( const char *dir, const char *rel, unsigned long &size ) = 0;
  /* label names the download in the progress */
  virtual bool download( const char *dir, const char *rel, ByteSink &sink, const char *label ) = 0;
  /* The file's path on the server, for messages. */
  virtual void describe( const char *dir, const char *rel, char *out ) = 0;
};

#endif
