/*
   A program of the store: a folder on the server with an INFO.INI (NAME, DESCRIPTION,
   VERSION, PLATFORM). Installed, its INFO.INI is in the installed folder too, and gives
   the installed version.
*/

#ifndef DOSINST_MODEL_PROGRAM_H
#define DOSINST_MODEL_PROGRAM_H

static const char InfoFile[] = "INFO.INI";

enum InstallStatus { StatusNew, StatusInstalled, StatusUpdate, StatusLocalOnly };

const char *statusText( InstallStatus status );

struct Program {
  char dir[13];
  char name[41];
  char desc[241];
  char version[17];
  char platform[9];
  char local[17]; /* the installed version, empty when not installed */
  bool onServer;

  void clear();
  void setDir( const char *folder );
  /* The name, or the folder without one. */
  const char *title() const;
  bool isInstalled() const;
  InstallStatus status() const;
  /* The server's INFO.INI: name, description, version, platform. */
  void readServerInfo( const char *ini );
  /* The installed INFO.INI: the installed version; name and description when the server
     gave none. */
  void readInstalledInfo( const char *ini );
};

#endif
