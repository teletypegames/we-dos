/*
   The menu screen: the title, the program list, the description of the selected
   program, the status line and the keys. As the Progress of the operations it shows
   what they do in the status line.
*/

#ifndef WEDOS_VIEW_MENU_VIEW_H
#define WEDOS_VIEW_MENU_VIEW_H

#include "../lib/doslib/core/progress.h"

class Canvas;
class Error;
class ListCursor;
class ProgramList;
struct BuildProfile;
struct Config;
struct Program;

class MenuView : public Progress {
public:
  enum { ListRows = 17 };

  MenuView( Canvas &canvas, const Config &config, const BuildProfile &profile );
  void open();
  void close();
  void draw( ProgramList &programs, const ListCursor &cursor );
  void report( const char *text );
  void showMessage( const char *text );
  void showQuestion( const char *text );
  void clearStatus();
  /* The error, or okText when ok. */
  void showResult( bool ok, const char *okText, const Error &error );

private:
  void drawRow( int row, Program *program, bool selected );
  void drawDescription( const Program *program );
  void status( const char *text, unsigned char attr );

  Canvas &canvas_;
  const Config &config_;
  const BuildProfile &profile_;
};

#endif
