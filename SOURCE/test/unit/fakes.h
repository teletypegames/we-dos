/*
   Test doubles of WEDOS's ports: the store, the self updater, the progress.
*/

#ifndef WEDOS_TEST_FAKES_H
#define WEDOS_TEST_FAKES_H

#include "../../lib/doslib/core/progress.h"
#include "../../platform/self_updater.h"
#include "../../repository/remote_program_repository.h"

/* The store as "DIR/PATH" entries with their contents. */
class FakeStore : public RemoteProgramRepository {
public:
  enum { MaxFiles = 32 };

  FakeStore();
  void add( const char *path, const char *content );
  /* A FILES.LST for the program with the CRC-32 and size of its files. */
  void addManifest( const char *dir );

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

  int connects;
  bool online;

private:
  int find( const char *path ) const;
  Fetch read( const char *dir, const char *name, char *buf, unsigned size );
  void children( const char *folder, NameList &names );

  const char *paths_[MaxFiles];
  const char *contents_[MaxFiles];
  char manifests_[4][256];
  char manifestPaths_[4][40];
  int count_, manifestCount_;
};

class FakeUpdater : public SelfUpdater {
public:
  FakeUpdater() : deferred( false ), finished( false ) {}
  bool completePending( int, char *[] ) { return false; }
  bool replaceLater( const char *, const char * ) {
    deferred = true;
    return true;
  }
  void finish() { finished = true; }

  bool deferred, finished;
};

class SilentProgress : public Progress {
public:
  void report( const char * ) {}
};

#endif
