#include <stdio.h>
#include <string.h>

#include "menu_controller.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/platform/idle.h"
#include "../lib/doslib/platform/keyboard.h"
#include "../lib/doslib/ui/keys.h"
#include "../model/build_profile.h"
#include "../model/config.h"
#include "../model/program_list.h"
#include "../service/catalog_service.h"
#include "../service/install_service.h"
#include "../service/remove_service.h"
#include "../view/menu_view.h"

MenuController::MenuController( CatalogService &catalog, InstallService &installer, RemoveService &remover,
                                ProgramList &programs, MenuView &view, Keyboard &keyboard, Idle &idle,
                                const Config &config, const BuildProfile &profile, Error &error )
  : catalog_( catalog ), installer_( installer ), remover_( remover ), programs_( programs ), view_( view ),
    keyboard_( keyboard ), idle_( idle ), config_( config ), profile_( profile ), error_( error ) {
  cursor_.setRows( MenuView::ListRows );
}

unsigned MenuController::waitKey() {
  while ( !keyboard_.ready() ) idle_.idle();
  return keyboard_.read();
}

void MenuController::redraw() {
  cursor_.setCount( programs_.count() );
  view_.draw( programs_, cursor_ );
}

void MenuController::loadCatalog() {
  char msg[40];
  view_.report( "Loading the program list..." );
  bool ok = catalog_.load();
  cursor_.place( 0, 0 );
  redraw();
  snprintf( msg, sizeof( msg ), "%d programs", programs_.count() );
  view_.showResult( ok, msg, error_ );
}

void MenuController::run() {
  keyboard_.begin();
  view_.open();
  redraw();
  loadCatalog();
  while ( handleKey( waitKey() ) ) {
  }
  view_.close();
  keyboard_.end();
}

bool MenuController::handleKey( unsigned key ) {
  unsigned char ch = keyAscii( key ), scan = keyScan( key );
  int oldSel = cursor_.sel();
  if ( ch == KeyEsc || ch == 'q' || ch == 'Q' ) return false;
  if ( isExtendedKey( key ) ) {
    if ( scan == ScanF5 ) {
      loadCatalog();
      return true;
    }
    if ( scan == ScanDel ) {
      if ( programs_.count() ) remove();
      return true;
    }
    moveBy( scan );
  }
  else if ( ch == KeyEnter && programs_.count() ) {
    install();
    return true;
  }
  cursor_.clamp();
  if ( cursor_.sel() != oldSel ) redraw();
  return true;
}

void MenuController::moveBy( unsigned char scan ) {
  int sel = cursor_.sel();
  int page = MenuView::ListRows - 1;
  if ( scan == ScanUp ) sel--;
  else if ( scan == ScanDown ) sel++;
  else if ( scan == ScanPgUp ) sel -= page;
  else if ( scan == ScanPgDn ) sel += page;
  else if ( scan == ScanHome ) sel = 0;
  else if ( scan == ScanEnd ) sel = programs_.count() - 1;
  cursor_.place( sel, cursor_.top() );
}

void MenuController::install() {
  Program &p = programs_.at( cursor_.sel() );
  if ( !p.onServer ) {
    view_.showMessage( " This program is not on the server." );
    return;
  }
  bool update = p.isInstalled();
  bool ok = installer_.install( p );
  redraw();
  char msg[120];
  snprintf( msg, sizeof( msg ), "%s %s %s%s", update ? "Updated" : "Installed", p.name, p.version,
            profile_.isSelf( p.dir ) ? " - restart WEDOS to use it" : "" );
  view_.showResult( ok, msg, error_ );
}

bool MenuController::confirmRemove( const Program &program ) {
  char msg[120];
  snprintf( msg, sizeof( msg ), " Remove %s from %s\\%s? (Y/N)", program.name, config_.dest, program.dir );
  view_.showQuestion( msg );
  unsigned char answer = keyAscii( waitKey() );
  if ( answer != 'y' && answer != 'Y' ) {
    view_.clearStatus();
    return false;
  }
  return true;
}

void MenuController::remove() {
  Program &p = programs_.at( cursor_.sel() );
  if ( !p.isInstalled() ) {
    view_.showMessage( " Not installed." );
    return;
  }
  if ( !confirmRemove( p ) ) return;
  char dir[13];
  strcpy( dir, p.dir );
  bool ok = remover_.remove( p );
  if ( ok && !p.onServer ) programs_.removeAt( cursor_.sel() );
  cursor_.setCount( programs_.count() );
  cursor_.clamp();
  redraw();
  char msg[120];
  snprintf( msg, sizeof( msg ), "Removed %s", dir );
  view_.showResult( ok, msg, error_ );
}
