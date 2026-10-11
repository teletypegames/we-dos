/*
   Where an install downloads a program before it replaces the installed one: a folder
   next to the program's folder. Paths in it are rel paths, as on the server. Failures go
   into the Error.
*/

#ifndef DOSINST_REPOSITORY_STAGING_AREA_H
#define DOSINST_REPOSITORY_STAGING_AREA_H

class FileSink;

/* Asked when a file cannot be replaced because it is in use (a running executable). */
class LockedFileHandler {
public:
  /* true when the file at to will be replaced by from later */
  virtual bool replaceLater( const char *from, const char *to ) = 0;
};

class StagingArea {
public:
  /* An empty staging folder for the program installed in target. */
  virtual bool prepare( const char *target ) = 0;
  /* Removes the still empty folder. */
  virtual void abandon() = 0;
  /* Removes the folder with what was downloaded, keeping the Error. */
  virtual void discard() = 0;

  virtual bool makeFolder( const char *rel ) = 0;
  /* A file to download into; NULL when it cannot be created. */
  virtual FileSink *openFile( const char *rel ) = 0;
  /* Closes the file; an incomplete one is deleted. false when it is not complete. */
  virtual bool closeFile( const char *rel, bool complete ) = 0;
  virtual bool hasFile( const char *rel ) = 0;

  /* The new INSTALL.LST. */
  virtual bool beginInstallList() = 0;
  virtual void addToInstallList( const char *rel ) = 0;
  virtual void endInstallList() = 0;
  virtual bool readInstallList( char *buf, unsigned size ) = 0;

  /* Moves the files into the program's folder, replacing what is there; INFO.INI last. */
  virtual bool commit( LockedFileHandler &locked ) = 0;
};

#endif
