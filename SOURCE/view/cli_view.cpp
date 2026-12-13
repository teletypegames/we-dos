#include <string.h>

#include "cli_view.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/platform/text_output.h"
#include "../model/build_profile.h"
#include "../model/program_list.h"

CliView::CliView( TextOutput &out ) : out_( out ) {}

void CliView::report( const char *text ) {
  if ( strstr( text, " bytes" ) == NULL ) printTo( out_, "%s\n", text );
}

void CliView::printList( ProgramList &programs ) {
  for ( int i = 0; i < programs.count(); i++ ) {
    Program &p = programs.at( i );
    printTo( out_, "%-8s  %-30.30s  %-10s  %-10s  %s\n", p.dir, p.name, p.onServer ? p.version : "-",
             p.isInstalled() ? p.local : "-", statusText( p.status() ) );
  }
}

void CliView::printError( const Error &error ) {
  printTo( out_, "Error: %s\n", error.text() );
}

void CliView::printMessage( const char *text ) {
  printTo( out_, "%s\n", text );
}

void CliView::printNotInStore( const char *dir ) {
  printTo( out_, "No program %s on the server\n", dir );
}

void CliView::printInstalled( const Program &program, const char *where ) {
  printTo( out_, "Installed %s %s to %s\n", program.name, program.version, where );
}

void CliView::printRemoved( const char *where ) {
  printTo( out_, "Removed %s\n", where );
}

void CliView::printUsage( const BuildProfile &profile ) {
  const char *me = profile.selfFolder;
  printTo( out_, "%s %s - install programs from an FTP server\n\n", profile.title, profile.version );
  printTo( out_, "  %-8s                 menu\n", me );
  printTo( out_, "  %-8s LIST            list the programs\n", me );
  printTo( out_, "  %-8s INSTALL folder  install or update a program\n", me );
  printTo( out_, "  %-8s REMOVE folder   remove an installed program\n\n", me );
  printTo( out_, "Settings are in WEDOS.CFG next to %s.EXE.\n", me );
}
