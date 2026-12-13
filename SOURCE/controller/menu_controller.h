/*
   The menu: arrows and paging move in the program list, Enter installs or updates, Del
   removes (after a Y), F5 reads the list again, Esc or Q quits.
*/

#ifndef WEDOS_CONTROLLER_MENU_CONTROLLER_H
#define WEDOS_CONTROLLER_MENU_CONTROLLER_H

#include "../lib/doslib/ui/list_cursor.h"

class CatalogService;
class Error;
class Idle;
class InstallService;
class Keyboard;
class MenuView;
class ProgramList;
class RemoveService;
struct BuildProfile;
struct Config;
struct Program;

class MenuController {
public:
  MenuController( CatalogService &catalog, InstallService &installer, RemoveService &remover, ProgramList &programs,
                  MenuView &view, Keyboard &keyboard, Idle &idle, const Config &config, const BuildProfile &profile,
                  Error &error );
  void run();

private:
  unsigned waitKey();
  void loadCatalog();
  bool handleKey( unsigned key );
  void moveBy( unsigned char scan );
  void install();
  void remove();
  bool confirmRemove( const Program &program );
  void redraw();

  CatalogService &catalog_;
  InstallService &installer_;
  RemoveService &remover_;
  ProgramList &programs_;
  MenuView &view_;
  Keyboard &keyboard_;
  Idle &idle_;
  const Config &config_;
  const BuildProfile &profile_;
  Error &error_;
  ListCursor cursor_;
};

#endif
