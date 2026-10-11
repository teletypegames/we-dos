/*
   The installed programs: DEST\<folder>, and DOSINST's own folder for DOSINST itself.
   Failures go into the Error.
*/

#ifndef DOSINST_REPOSITORY_INSTALLED_PROGRAM_REPOSITORY_H
#define DOSINST_REPOSITORY_INSTALLED_PROGRAM_REPOSITORY_H

class NameList;

class InstalledProgramRepository {
public:
  /* The folder the program is (or would be) installed in. */
  virtual void locate( const char *dir, char *out ) = 0;
  virtual bool isInstalled( const char *dir ) = 0;
  /* The installed INFO.INI, terminated. */
  virtual bool readInfo( const char *dir, char *buf, unsigned size ) = 0;
  /* The folders in DEST that have an INFO.INI (at most max). */
  virtual void listInstalled( NameList &names, int max ) = 0;
  /* The installed INSTALL.LST, terminated. */
  virtual bool readInstallList( const char *dir, char *buf, unsigned size ) = 0;
  /* A file of the program, and the folders this leaves empty. */
  virtual void removeFile( const char *dir, const char *rel ) = 0;
  /* The program's folder with everything in it. */
  virtual bool remove( const char *dir ) = 0;
};

#endif
