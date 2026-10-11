/*
   DOSINST on Win32 (Windows 95 and later): Winsock 1.1, and the same 80x25 text screen in
   a console screen buffer of its own. See PLATFORM.H.
*/

#include <windows.h>
#include <winsock.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PLATFORM.H"

const char *PlatName = "WIN32";
const char *PlatSelfFolder = "DOSINSTW";
const char *PlatOtherFolder = "DOSINST";

volatile int Interrupted = 0;

static BOOL WINAPI ctrlHandler( DWORD type ) {
  if ( type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT ) {
    Interrupted = 1;
    return TRUE;
  }
  return FALSE;
}

/* Windows runs DOS programs too. */
int platAccepts( const char *platform ) {
  return *platform == 0 || stricmp( platform, "DOS" ) == 0 || stricmp( platform, "WIN32" ) == 0;
}

void platExeDir( const char *argv0, char *out, int size ) {
  if ( GetModuleFileNameA( NULL, out, size ) == 0 ) {
    strncpy( out, argv0, size - 1 );
    out[size - 1] = 0;
  }
  char *slash = strrchr( out, '\\' );
  if ( slash ) *slash = 0;
  else GetCurrentDirectoryA( size, out );
  if ( strlen( out ) == 2 ) strcat( out, "\\" );
}


/* ---------------------------------------------------------------- self update */

/* DOSINSTW.EXE cannot be overwritten while it runs. The update moves the new executable in
   as DOSINSTW.NEW; when DOSINSTW exits, DOSINSTW.NEW is started with /REPLACE, waits until
   the old process has gone, and copies itself over DOSINSTW.EXE. The next start deletes the
   DOSINSTW.NEW that is left. */

static char PendingNew[MAX_PATH] = "";
static char PendingTarget[MAX_PATH] = "";

static void newName( const char *exe, char *out ) {
  strcpy( out, exe );
  char *dot = strrchr( out, '.' );
  char *slash = strrchr( out, '\\' );
  if ( dot && ( slash == NULL || dot > slash ) ) *dot = 0;
  strcat( out, ".NEW" );
}

int platStartup( int argc, char *argv[] ) {
  char self[MAX_PATH], stale[MAX_PATH];
  GetModuleFileNameA( NULL, self, sizeof( self ) );
  if ( argc == 3 && stricmp( argv[1], "/REPLACE" ) == 0 ) {
    for ( int tries = 0; tries < 120; tries++ ) {
      SetFileAttributesA( argv[2], FILE_ATTRIBUTE_NORMAL );
      if ( CopyFileA( self, argv[2], FALSE ) ) break;
      Sleep( 500 );
    }
    return 1;
  }
  newName( self, stale );
  if ( stricmp( stale, self ) != 0 ) DeleteFileA( stale );
  return 0;
}

int platDeferSelf( const char *from, const char *to ) {
  char next[MAX_PATH];
  newName( to, next );
  SetFileAttributesA( next, FILE_ATTRIBUTE_NORMAL );
  DeleteFileA( next );
  if ( !MoveFileA( from, next ) ) return -1;
  strcpy( PendingNew, next );
  strcpy( PendingTarget, to );
  return 0;
}

void platFinishSelf( void ) {
  if ( PendingNew[0] == 0 ) return;
  char cmd[2 * MAX_PATH + 32];
  sprintf( cmd, "\"%s\" /REPLACE \"%s\"", PendingNew, PendingTarget );
  STARTUPINFOA si;
  PROCESS_INFORMATION pi;
  memset( &si, 0, sizeof( si ) );
  si.cb = sizeof( si );
  if ( CreateProcessA( PendingNew, cmd, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi ) ) {
    CloseHandle( pi.hThread );
    CloseHandle( pi.hProcess );
  }
  PendingNew[0] = 0;
}


/* ---------------------------------------------------------------- network */

#define MAX_HANDLES 4

static SOCKET Sockets[MAX_HANDLES];
static int Used[MAX_HANDLES];
static int Started = 0;

const char *netStart( void ) {
  if ( Started ) return NULL;
  WSADATA wsa;
  if ( WSAStartup( MAKEWORD( 1, 1 ), &wsa ) ) return "Cannot start Winsock";
  SetConsoleCtrlHandler( ctrlHandler, TRUE );
  Started = 1;
  return NULL;
}

void netStop( void ) {
  if ( Started ) WSACleanup( );
  Started = 0;
}

int netResolve( const char *host, unsigned char ip[4] ) {
  unsigned long addr = inet_addr( host );
  if ( addr == INADDR_NONE ) {
    struct hostent *he = gethostbyname( host );
    if ( he == NULL || he->h_length != 4 ) return -1;
    memcpy( &addr, he->h_addr_list[0], 4 );
  }
  memcpy( ip, &addr, 4 );
  return 0;
}

int netConnect( const unsigned char ip[4], unsigned port, unsigned recvSize ) {
  int h;
  for ( h = 0; h < MAX_HANDLES && Used[h]; h++ );
  if ( h == MAX_HANDLES ) return -1;
  SOCKET s = socket( AF_INET, SOCK_STREAM, 0 );
  if ( s == INVALID_SOCKET ) return -1;
  int size = recvSize;
  setsockopt( s, SOL_SOCKET, SO_RCVBUF, (const char *)&size, sizeof( size ) );
  struct sockaddr_in sa;
  memset( &sa, 0, sizeof( sa ) );
  sa.sin_family = AF_INET;
  sa.sin_port = htons( (unsigned short)port );
  memcpy( &sa.sin_addr, ip, 4 );
  if ( connect( s, (struct sockaddr *)&sa, sizeof( sa ) ) == SOCKET_ERROR ) {
    closesocket( s );
    return -1;
  }
  unsigned long nonBlocking = 1;
  ioctlsocket( s, FIONBIO, &nonBlocking );
  Sockets[h] = s;
  Used[h] = 1;
  return h;
}

int netSend( int h, const char *buf, unsigned len ) {
  int n = send( Sockets[h], buf, len, 0 );
  if ( n == SOCKET_ERROR ) return WSAGetLastError( ) == WSAEWOULDBLOCK ? 0 : -1;
  return n;
}

/* Waits up to 20 ms for data, so the callers' polling loops do not spin. */
int netRecv( int h, char *buf, unsigned len ) {
  fd_set readable;
  struct timeval tv = { 0, 20000 };
  FD_ZERO( &readable );
  FD_SET( Sockets[h], &readable );
  if ( select( 0, &readable, NULL, NULL, &tv ) <= 0 ) return 0;
  int n = recv( Sockets[h], buf, len, 0 );
  if ( n == 0 ) return -2;
  if ( n == SOCKET_ERROR ) return WSAGetLastError( ) == WSAEWOULDBLOCK ? 0 : -1;
  return n;
}

void netClose( int h ) {
  if ( h < 0 || h >= MAX_HANDLES || !Used[h] ) return;
  closesocket( Sockets[h] );
  Used[h] = 0;
}

void netIdle( void ) {
  Sleep( 10 );
}

unsigned long nowMs( void ) {
  return GetTickCount( );
}


/* ---------------------------------------------------------------- screen */

#define COLS 80
#define ROWS 25

static HANDLE Screen = INVALID_HANDLE_VALUE;
static HANDLE OldScreen = INVALID_HANDLE_VALUE;
static HANDLE Input = INVALID_HANDLE_VALUE;
static DWORD OldInputMode;
static CHAR_INFO Cells[ROWS * COLS];

void scrInit( void ) {
  OldScreen = GetStdHandle( STD_OUTPUT_HANDLE );
  Input = GetStdHandle( STD_INPUT_HANDLE );
  GetConsoleMode( Input, &OldInputMode );
  SetConsoleMode( Input, 0 );
  SetConsoleCtrlHandler( ctrlHandler, TRUE );
  Screen = CreateConsoleScreenBuffer( GENERIC_READ | GENERIC_WRITE, 0, NULL, CONSOLE_TEXTMODE_BUFFER, NULL );
  if ( Screen == INVALID_HANDLE_VALUE ) Screen = OldScreen;
  COORD size = { COLS, ROWS };
  SMALL_RECT window = { 0, 0, COLS - 1, ROWS - 1 };
  SetConsoleScreenBufferSize( Screen, size );
  SetConsoleWindowInfo( Screen, TRUE, &window );
  CONSOLE_CURSOR_INFO cursor = { 25, FALSE };
  SetConsoleCursorInfo( Screen, &cursor );
  SetConsoleActiveScreenBuffer( Screen );
  for ( int i = 0; i < ROWS * COLS; i++ ) {
    Cells[i].Char.AsciiChar = ' ';
    Cells[i].Attributes = 0x07;
  }
}

void scrDone( void ) {
  SetConsoleActiveScreenBuffer( OldScreen );
  if ( Screen != OldScreen ) CloseHandle( Screen );
  SetConsoleMode( Input, OldInputMode );
}

void scrPut( int x, int y, const char *s, unsigned char attr, int width ) {
  int n = 0;
  for ( int i = 0; i < width && x + i < COLS; i++, n++ ) {
    CHAR_INFO *c = &Cells[y * COLS + x + i];
    c->Char.AsciiChar = *s ? *s++ : ' ';
    c->Attributes = attr;
  }
  COORD size = { COLS, ROWS };
  COORD from = { (SHORT)x, (SHORT)y };
  SMALL_RECT rect = { (SHORT)x, (SHORT)y, (SHORT)( x + n - 1 ), (SHORT)y };
  WriteConsoleOutputA( Screen, Cells, size, from, &rect );
}

static unsigned Pending = 0;

int keyReady( void ) {
  INPUT_RECORD rec;
  DWORD count;
  while ( Pending == 0 ) {
    if ( !GetNumberOfConsoleInputEvents( Input, &count ) || count == 0 ) return 0;
    if ( !ReadConsoleInputA( Input, &rec, 1, &count ) || count == 0 ) return 0;
    if ( rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown ) continue;
    unsigned scan = rec.Event.KeyEvent.wVirtualScanCode & 0xFF;
    unsigned char ch = (unsigned char)rec.Event.KeyEvent.uChar.AsciiChar;
    if ( ch == 0 && ( scan == 0x2A || scan == 0x36 || scan == 0x1D || scan == 0x38 || scan == 0x3A ) ) continue;
    Pending = ( scan << 8 ) | ch;
  }
  return 1;
}

unsigned keyRead( void ) {
  while ( !keyReady( ) ) Sleep( 10 );
  unsigned key = Pending;
  Pending = 0;
  return key;
}

void scrDump( const char *file ) {
  FILE *f = fopen( file, "wb" );
  if ( f == NULL ) return;
  for ( int i = 0; i < ROWS * COLS; i++ ) {
    fputc( Cells[i].Char.AsciiChar, f );
    fputc( (unsigned char)Cells[i].Attributes, f );
  }
  fclose( f );
}
