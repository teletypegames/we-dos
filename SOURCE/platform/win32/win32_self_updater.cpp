#include <stdio.h>
#include <string.h>

#include "win32_self_updater.h"
#include "../../lib/doslib/core/str.h"

static void newName( const char *exe, char *out ) {
  strcpy( out, exe );
  char *dot = strrchr( out, '.' );
  char *slash = strrchr( out, '\\' );
  if ( dot && ( slash == NULL || dot > slash ) ) *dot = 0;
  strcat( out, ".NEW" );
}

Win32SelfUpdater::Win32SelfUpdater() {
  pendingNew_[0] = pendingTarget_[0] = 0;
}

bool Win32SelfUpdater::completePending( int argc, char *argv[] ) {
  char self[MAX_PATH], stale[MAX_PATH];
  GetModuleFileNameA( NULL, self, sizeof( self ) );
  if ( argc == 3 && cmpi( argv[1], "/REPLACE" ) == 0 ) {
    for ( int tries = 0; tries < 120; tries++ ) {
      SetFileAttributesA( argv[2], FILE_ATTRIBUTE_NORMAL );
      if ( CopyFileA( self, argv[2], FALSE ) ) break;
      Sleep( 500 );
    }
    return true;
  }
  newName( self, stale );
  if ( cmpi( stale, self ) != 0 ) DeleteFileA( stale );
  return false;
}

bool Win32SelfUpdater::replaceLater( const char *from, const char *to ) {
  char next[MAX_PATH];
  newName( to, next );
  SetFileAttributesA( next, FILE_ATTRIBUTE_NORMAL );
  DeleteFileA( next );
  if ( !MoveFileA( from, next ) ) return false;
  strcpy( pendingNew_, next );
  strcpy( pendingTarget_, to );
  return true;
}

void Win32SelfUpdater::finish() {
  if ( pendingNew_[0] == 0 ) return;
  char cmd[2 * MAX_PATH + 32];
  snprintf( cmd, sizeof( cmd ), "\"%s\" /REPLACE \"%s\"", pendingNew_, pendingTarget_ );
  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  memset( &si, 0, sizeof( si ) );
  si.cb = sizeof( si );
  if ( CreateProcessA( pendingNew_, cmd, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi ) ) {
    CloseHandle( pi.hThread );
    CloseHandle( pi.hProcess );
  }
  pendingNew_[0] = 0;
}
