#include <stddef.h>
#include <string.h>

#include "wedos.h"
#include "../controller/cli_controller.h"
#include "../controller/menu_controller.h"
#include "../lib/doslib/core/error.h"
#include "../lib/doslib/core/str.h"
#include "../lib/doslib/platform/idle.h"
#include "../lib/doslib/platform/network.h"
#include "../lib/doslib/platform/text_output.h"
#include "../lib/doslib/ui/canvas.h"
#include "../model/build_profile.h"
#include "../model/config.h"
#include "../model/program_list.h"
#include "../platform/self_updater.h"
#include "../repository/fs/fs_installed_program_repository.h"
#include "../repository/fs/fs_staging_area.h"
#include "../repository/ftp/ftp_program_repository.h"
#include "../repository/fs/ini_config_repository.h"
#include "../service/catalog_service.h"
#include "../service/install_service.h"
#include "../service/remove_service.h"
#include "../view/cli_view.h"
#include "../view/menu_view.h"

class NetworkIdle : public Idle {
public:
  explicit NetworkIdle( Network &network ) : network_( network ) {}
  void idle() { network_.idle(); }

private:
  Network &network_;
};

enum Command { CommandMenu, CommandList, CommandInstall, CommandRemove, CommandUsage };

static bool isHelp( const char *arg ) {
  return strcmp( arg, "/?" ) == 0 || cmpi( arg, "-h" ) == 0;
}

static Command commandOf( int argc, char *argv[] ) {
  if ( argc == 1 ) return CommandMenu;
  if ( cmpi( argv[1], "LIST" ) == 0 ) return CommandList;
  if ( cmpi( argv[1], "INSTALL" ) == 0 && argc == 3 ) return CommandInstall;
  if ( cmpi( argv[1], "REMOVE" ) == 0 && argc == 3 ) return CommandRemove;
  return CommandUsage;
}

/* WEDOS put together: the members are built in this order. */
struct Wedos {
  Wedos( Machine &m, Progress &progress );

  Error error;
  Config config;
  ProgramList programs;
  FtpProgramRepository remote;
  FsInstalledProgramRepository installed;
  FsStagingArea staging;
  CatalogService catalog;
  InstallService installer;
  RemoveService remover;
};

Wedos::Wedos( Machine &m, Progress &progress )
  : remote( m.network, m.clock, config, progress, error ), installed( m.fs, config.dest, m.selfDir, m.profile, error ),
    staging( m.fs, error ), catalog( remote, installed, m.profile, programs, error ),
    installer( remote, installed, staging, m.updater, catalog, m.profile, progress, error ),
    remover( installed, m.profile, error ) {}

/* The progress goes to the view of the command, which only exists after the config. */
class ProgressRelay : public Progress {
public:
  ProgressRelay() : target( NULL ) {}
  void report( const char *text ) {
    if ( target ) target->report( text );
  }
  Progress *target;
};

static int runCommand( Machine &m, Wedos &app, Command command, char *argv[] ) {
  CliView cliView( m.out );
  CliController cli( app.catalog, app.installer, app.remover, app.programs, cliView, m.profile, app.error );
  if ( command == CommandUsage ) return cli.usage( 1 );
  if ( command == CommandList ) return cli.list();
  if ( command == CommandInstall ) return cli.install( argv[2] );
  return cli.remove( argv[2] );
}

static void runMenu( Machine &m, Wedos &app, ProgressRelay &relay ) {
  Canvas canvas( m.screen );
  MenuView view( canvas, app.config, m.profile );
  NetworkIdle idle( m.network );
  MenuController menu( app.catalog, app.installer, app.remover, app.programs, view, m.keyboard, idle, app.config,
                       m.profile, app.error );
  relay.target = &view;
  menu.run();
  relay.target = NULL;
}

/* WEDOS started from DEST\DOSINST does not delete its own folder. */
static bool runsFromFormerFolder( Machine &m, const Config &config ) {
  if ( m.profile.formerFolder == NULL ) return false;
  char former[160];
  joinLocal( former, config.dest, m.profile.formerFolder );
  return cmpi( former, m.selfDir ) == 0;
}

int runWedos( Machine &m, int argc, char *argv[] ) {
  if ( m.updater.completePending( argc, argv ) ) return 0;
  CliView cliView( m.out );
  if ( argc > 1 && isHelp( argv[1] ) ) {
    cliView.printUsage( m.profile );
    return 0;
  }
  ProgressRelay relay;
  Wedos *app = new Wedos( m, relay );
  if ( app == NULL ) {
    cliView.printMessage( "Not enough memory" );
    return 1;
  }
  int rc = 1;
  IniConfigRepository configs( m.fs, m.selfDir, m.profile.formerFolder, app->error );
  if ( !configs.load( app->config ) ) cliView.printMessage( app->error.text() );
  else {
    if ( !runsFromFormerFolder( m, app->config ) ) app->remover.removeFormer();
    Command command = commandOf( argc, argv );
    relay.target = &cliView;
    if ( command == CommandMenu ) {
      runMenu( m, *app, relay );
      rc = 0;
    }
    else rc = runCommand( m, *app, command, argv );
    app->remote.shutdown();
    m.updater.finish();
  }
  delete app;
  return rc;
}
