#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "menu_view.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/ui/canvas.h"
#include "../lib/doslib/ui/list_cursor.h"
#include "../model/build_profile.h"
#include "../model/config.h"
#include "../model/program_list.h"

enum { Cols = Canvas::Cols, ListTop = 2, StatusRow = Canvas::Rows - 2, KeysRow = Canvas::Rows - 1 };

static const unsigned char AttrTitle = 0x1F;
static const unsigned char AttrHead = 0x70;
static const unsigned char AttrText = 0x07;
static const unsigned char AttrSelected = 0x1F;
static const unsigned char AttrNew = 0x0B;
static const unsigned char AttrUpdate = 0x0E;
static const unsigned char AttrLocal = 0x08;
static const unsigned char AttrDesc = 0x07;
static const unsigned char AttrStatus = 0x0F;
static const unsigned char AttrError = 0x4F;
static const unsigned char AttrKeys = 0x70;

static void fieldf( Canvas &canvas, int col, int row, unsigned char attr, int width, const char *fmt, ... ) {
  char buf[160];
  va_list ap;
  va_start( ap, fmt );
  vsnprintf( buf, sizeof( buf ), fmt, ap );
  va_end( ap );
  canvas.field( col, row, buf, attr, width );
}

MenuView::MenuView( Canvas &canvas, const Config &config, const BuildProfile &profile )
  : canvas_( canvas ), config_( config ), profile_( profile ) {}

void MenuView::open() {
  canvas_.screen().begin();
  canvas_.screen().hideCursor();
}

void MenuView::close() {
  canvas_.screen().end();
}

static unsigned char statusAttr( InstallStatus status ) {
  if ( status == StatusNew ) return AttrNew;
  if ( status == StatusUpdate ) return AttrUpdate;
  if ( status == StatusLocalOnly ) return AttrLocal;
  return AttrText;
}

void MenuView::drawRow( int row, Program *p, bool selected ) {
  if ( p == NULL ) {
    canvas_.field( 0, ListTop + row, "", AttrText, Cols );
    return;
  }
  InstallStatus status = p->status();
  fieldf( canvas_, 0, ListTop + row, selected ? AttrSelected : statusAttr( status ), Cols,
          " %-34.34s %-9s %-11.11s %-11.11s %s", p->title(), p->dir, p->onServer ? p->version : "-",
          p->isInstalled() ? p->local : "-", statusText( status ) );
}

void MenuView::drawDescription( const Program *program ) {
  const char *s = program ? program->desc : "";
  for ( int row = 0; row < 3; row++ ) {
    char line[Cols];
    int len = strlen( s );
    int take = len > 78 ? 78 : len;
    if ( len > 78 ) {
      int cut = take;
      while ( cut > 0 && s[cut] != ' ' ) cut--;
      if ( cut > 0 ) take = cut;
    }
    memcpy( line, s, take );
    line[take] = 0;
    fieldf( canvas_, 0, ListTop + ListRows + 1 + row, AttrDesc, Cols, " %s", line );
    s += take;
    while ( *s == ' ' ) s++;
  }
}

void MenuView::draw( ProgramList &programs, const ListCursor &cursor ) {
  fieldf( canvas_, 0, 0, AttrTitle, Cols, " %s %s  -  %s:%u%s  ->  %s", profile_.title, profile_.version,
          config_.server, config_.port, config_.root, config_.dest );
  fieldf( canvas_, 0, 1, AttrHead, Cols, " %-34s %-9s %-11s %-11s %s", "Program", "Folder", "Server", "Installed",
          "Status" );
  for ( int row = 0; row < ListRows; row++ ) {
    int i = cursor.top() + row;
    drawRow( row, i < programs.count() ? &programs.at( i ) : NULL, i == cursor.sel() );
  }
  canvas_.field( 0, ListTop + ListRows, "", AttrHead, Cols );
  if ( programs.count() > ListRows ) {
    fieldf( canvas_, 66, ListTop + ListRows, AttrHead, 14, "%3d/%-3d", cursor.sel() + 1, programs.count() );
  }
  drawDescription( programs.count() ? &programs.at( cursor.sel() ) : NULL );
  canvas_.field( 0, KeysRow, " Enter Install/Update   Del Remove   F5 Refresh   Esc Quit", AttrKeys, Cols );
  canvas_.flush();
}

void MenuView::status( const char *text, unsigned char attr ) {
  canvas_.field( 0, StatusRow, text, attr, Cols );
  canvas_.flush();
}

void MenuView::report( const char *text ) {
  char line[Cols + 1];
  snprintf( line, sizeof( line ), " %.78s", text );
  status( line, AttrStatus );
}

void MenuView::showMessage( const char *text ) {
  status( text, AttrStatus );
}

void MenuView::showQuestion( const char *text ) {
  status( text, AttrError );
}

void MenuView::clearStatus() {
  status( "", AttrStatus );
}

void MenuView::showResult( bool ok, const char *okText, const Error &error ) {
  char line[Cols + 1];
  if ( ok ) {
    snprintf( line, sizeof( line ), " %.78s", okText );
    status( line, AttrStatus );
  }
  else {
    snprintf( line, sizeof( line ), " Error: %.70s", error.isSet() ? error.text() : "failed" );
    status( line, AttrError );
  }
}
