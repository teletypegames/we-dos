/*
   INSTALL.LST in an installed program's folder: the files the install put there, one
   path per line. An update deletes the files of the old list the new one does not have.
*/

#ifndef DOSINST_MODEL_INSTALL_LIST_H
#define DOSINST_MODEL_INSTALL_LIST_H

static const char InstallListFile[] = "INSTALL.LST";

class InstallList {
public:
  enum { Size = 16384u, PathSize = 128 };

  explicit InstallList( const char *text );
  bool contains( const char *path ) const;
  /* The next path into out (PathSize bytes); false at the end. */
  bool next( char *out );
  /* The next path of this list that other does not have and that stays inside the
     program's folder. */
  bool nextMissingFrom( const InstallList &other, char *out );

private:
  const char *text_;
  const char *pos_;
};

#endif
