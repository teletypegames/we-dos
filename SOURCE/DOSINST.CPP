/*
   DOSINST - installs, updates and removes programs from an FTP server.

   Every folder in the server's root is one program, described by its INFO.INI
   (NAME, DESCRIPTION, VERSION). Installing copies the whole folder to DEST\<folder>,
   INFO.INI included, so the installed version is read from there. Removing deletes
   DEST\<folder>. The DOSINST folder of the server is DOSINST itself: it goes to the
   folder of DOSINST.EXE, without touching DOSINST.CFG.

   An install or update first downloads the folder to <parent>\_DINEW and checks every
   file (CRC32 and size from the server's FILES.LST, or the size from SIZE), and only then
   moves the files into place, INFO.INI last. INSTALL.LST lists the installed files, so an
   update deletes the files the new version no longer has and keeps everything else.

   This file is the same for DOS and Win32; PLATFORM.H is what differs (PLATDOS.CPP:
   mTCP, GPLv3, see MTCP\COPYING.TXT; PLATW32.CPP: Winsock and the console).
*/

#include <dos.h>
#include <direct.h>
#include <io.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PLATFORM.H"


#define VERSION_STR    "0.3.0"

#define MAX_PROGS      (200)
#define LIST_BUF_SIZE  (8192)
#define INI_BUF_SIZE   (2048)
#define CTRL_RECV_SIZE (1024)
#define DATA_RECV_SIZE (8192)
#define REPLY_TIMEOUT  (20000ul)
#define DATA_TIMEOUT   (30000ul)
#define MAX_DEPTH      (8)
#define MANIFEST_SIZE  (16384u)

#define TEMP_DIR       "_DINEW"
#define SERVER_LIST    "FILES.LST"
#define LOCAL_LIST     "INSTALL.LST"

struct Program {
  char dir[13];
  char name[41];
  char desc[241];
  char version[17];
  char platform[9];
  char local[17];
  uint8_t onServer;
};

enum Status { ST_NEW, ST_OK, ST_UPDATE, ST_LOCAL };

static const char *StatusText[] = { "new", "installed", "UPDATE", "local only" };


static char CfgServer[80]   = "";
static uint16_t CfgPort     = 21;
static char CfgUser[40]     = "anonymous";
static char CfgPass[40]     = "dosinst@";
static char CfgRoot[80]     = "/";
static char CfgDest[64]     = "C:\\APPS";
static char SelfDir[128]    = "";

static Program *Progs;
static int ProgCount;

static unsigned char ServerIp[4];
static int Ctrl = -1;
static int Data = -1;

static char CtrlRecv[512];
static int CtrlRecvLen, CtrlRecvPos;
static char Reply[256];
static char XferBuf[2048];

static uint8_t NetUp = 0;
static uint8_t Interactive = 0;
static char LastError[80] = "";


static void setError( const char *fmt, ... ) {
  va_list ap;
  va_start( ap, fmt );
  vsprintf( LastError, fmt, ap );
  va_end( ap );
}

static void progress( const char *fmt, ... );


/* ---------------------------------------------------------------- strings */

static char *trim( char *s ) {
  while ( *s == ' ' || *s == '\t' ) s++;
  char *e = s + strlen( s );
  while ( e > s && ( e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n' ) ) e--;
  *e = 0;
  return s;
}

static void copyStr( char *dst, const char *src, int size ) {
  strncpy( dst, src, size - 1 );
  dst[size - 1] = 0;
}

static void joinRemote( char *out, const char *a, const char *b ) {
  strcpy( out, a );
  int len = strlen( out );
  if ( len == 0 || out[len - 1] != '/' ) strcat( out, "/" );
  strcat( out, b );
}

static void joinLocal( char *out, const char *a, const char *b ) {
  strcpy( out, a );
  int len = strlen( out );
  if ( len == 0 || out[len - 1] != '\\' ) strcat( out, "\\" );
  strcat( out, b );
}

static int isDosName( const char *name ) {
  static const char *bad = " \"*+,/:;<=>?[\\]|";
  int base = 0, ext = 0, dot = 0;
  if ( *name == 0 || *name == '.' ) return 0;
  for ( const char *p = name; *p; p++ ) {
    if ( (uint8_t)*p < 32 || strchr( bad, *p ) ) return 0;
    if ( *p == '.' ) {
      if ( dot ) return 0;
      dot = 1;
    }
    else if ( dot ) ext++;
    else base++;
  }
  return base >= 1 && base <= 8 && ext <= 3;
}


/* ---------------------------------------------------------------- CRC32 (zlib) */

static uint32_t CrcTable[256];

static void crcInit( void ) {
  for ( uint16_t i = 0; i < 256; i++ ) {
    uint32_t c = i;
    for ( int k = 0; k < 8; k++ ) c = ( c & 1 ) ? 0xEDB88320ul ^ ( c >> 1 ) : c >> 1;
    CrcTable[i] = c;
  }
}

static uint32_t crcUpdate( uint32_t crc, const uint8_t *buf, uint16_t len ) {
  crc = ~crc;
  while ( len-- ) crc = CrcTable[( crc ^ *buf++ ) & 0xFF] ^ ( crc >> 8 );
  return ~crc;
}


/* ---------------------------------------------------------------- INI files */

static void parseIni( char *text, Program *p, uint8_t remote ) {
  char *line = text;
  while ( line && *line ) {
    char *next = strchr( line, '\n' );
    if ( next ) *next++ = 0;
    char *s = trim( line );
    char *eq = strchr( s, '=' );
    if ( *s != ';' && *s != '[' && eq ) {
      *eq = 0;
      char *key = trim( s );
      char *val = trim( eq + 1 );
      if ( remote ) {
        if ( stricmp( key, "NAME" ) == 0 ) copyStr( p->name, val, sizeof( p->name ) );
        else if ( stricmp( key, "DESCRIPTION" ) == 0 ) copyStr( p->desc, val, sizeof( p->desc ) );
        else if ( stricmp( key, "VERSION" ) == 0 ) copyStr( p->version, val, sizeof( p->version ) );
        else if ( stricmp( key, "PLATFORM" ) == 0 ) copyStr( p->platform, val, sizeof( p->platform ) );
      }
      else {
        if ( stricmp( key, "VERSION" ) == 0 ) copyStr( p->local, val, sizeof( p->local ) );
        else if ( stricmp( key, "NAME" ) == 0 && p->name[0] == 0 ) copyStr( p->name, val, sizeof( p->name ) );
        else if ( stricmp( key, "DESCRIPTION" ) == 0 && p->desc[0] == 0 ) copyStr( p->desc, val, sizeof( p->desc ) );
      }
    }
    line = next;
  }
}

static int readFile( const char *path, char *buf, int size ) {
  FILE *f = fopen( path, "rb" );
  if ( f == NULL ) return -1;
  int n = fread( buf, 1, size - 1, f );
  fclose( f );
  buf[n] = 0;
  return n;
}

static int isSelf( const char *dir ) {
  return stricmp( dir, PlatSelfFolder ) == 0;
}

/* Where a program is installed: DEST\<folder>, or the folder of DOSINST.EXE for DOSINST. */
static void progDir( char *out, const char *dir ) {
  if ( isSelf( dir ) ) strcpy( out, SelfDir );
  else joinLocal( out, CfgDest, dir );
}

static int isInstalled( const char *dir ) {
  char path[128];
  progDir( path, dir );
  joinLocal( path, path, "INFO.INI" );
  return access( path, 0 ) == 0;
}

static void readLocal( Program *p ) {
  static char buf[INI_BUF_SIZE];
  char path[128];
  p->local[0] = 0;
  progDir( path, p->dir );
  joinLocal( path, path, "INFO.INI" );
  if ( readFile( path, buf, sizeof( buf ) ) >= 0 ) {
    parseIni( buf, p, 0 );
    if ( p->local[0] == 0 ) strcpy( p->local, "?" );
  }
  else if ( isSelf( p->dir ) ) strcpy( p->local, VERSION_STR );
}

static Status statusOf( Program *p ) {
  if ( !p->onServer ) return ST_LOCAL;
  if ( p->local[0] == 0 ) return ST_NEW;
  if ( stricmp( p->local, p->version ) == 0 ) return ST_OK;
  return ST_UPDATE;
}

static int loadConfig( void ) {
  static char buf[INI_BUF_SIZE];
  char path[160];
  joinLocal( path, SelfDir, "DOSINST.CFG" );
  if ( readFile( path, buf, sizeof( buf ) ) < 0 ) {
    printf( "Cannot read %s\n", path );
    return -1;
  }
  char *line = buf;
  while ( line && *line ) {
    char *next = strchr( line, '\n' );
    if ( next ) *next++ = 0;
    char *s = trim( line );
    char *eq = strchr( s, '=' );
    if ( *s != ';' && *s != '[' && eq ) {
      *eq = 0;
      char *key = trim( s );
      char *val = trim( eq + 1 );
      if ( stricmp( key, "SERVER" ) == 0 ) copyStr( CfgServer, val, sizeof( CfgServer ) );
      else if ( stricmp( key, "PORT" ) == 0 ) CfgPort = atoi( val );
      else if ( stricmp( key, "USER" ) == 0 ) copyStr( CfgUser, val, sizeof( CfgUser ) );
      else if ( stricmp( key, "PASSWORD" ) == 0 ) copyStr( CfgPass, val, sizeof( CfgPass ) );
      else if ( stricmp( key, "PATH" ) == 0 ) copyStr( CfgRoot, val, sizeof( CfgRoot ) );
      else if ( stricmp( key, "DEST" ) == 0 ) copyStr( CfgDest, val, sizeof( CfgDest ) );
    }
    line = next;
  }
  if ( CfgServer[0] == 0 ) {
    printf( "SERVER is missing from %s\n", path );
    return -1;
  }
  int len = strlen( CfgDest );
  if ( len > 3 && CfgDest[len - 1] == '\\' ) CfgDest[len - 1] = 0;
  return 0;
}


/* ---------------------------------------------------------------- local files */

static int makeDirs( const char *path ) {
  char tmp[128];
  copyStr( tmp, path, sizeof( tmp ) );
  for ( char *p = tmp + 3; *p; p++ ) {
    if ( *p == '\\' ) {
      *p = 0;
      mkdir( tmp );
      *p = '\\';
    }
  }
  mkdir( tmp );
  struct find_t ft;
  unsigned missing = _dos_findfirst( tmp, _A_SUBDIR | _A_HIDDEN | _A_SYSTEM, &ft );
  int isDir = !missing && ( ft.attrib & _A_SUBDIR );
  if ( !missing ) _dos_findclose( &ft );
  if ( !isDir ) {
    setError( "Cannot create %s", path );
    return -1;
  }
  return 0;
}

static int removeTree( const char *path ) {
  char pattern[128], child[128];
  struct find_t ft;
  int rc = 0;
  joinLocal( pattern, path, "*.*" );
  unsigned more = _dos_findfirst( pattern, _A_SUBDIR | _A_HIDDEN | _A_SYSTEM | _A_RDONLY, &ft );
  int opened = ( more == 0 );
  while ( more == 0 ) {
    if ( strcmp( ft.name, "." ) != 0 && strcmp( ft.name, ".." ) != 0 ) {
      joinLocal( child, path, ft.name );
      if ( ft.attrib & _A_SUBDIR ) {
        if ( removeTree( child ) ) rc = -1;
      }
      else {
        _dos_setfileattr( child, _A_NORMAL );
        if ( unlink( child ) ) {
          setError( "Cannot delete %s", child );
          rc = -1;
        }
      }
    }
    more = _dos_findnext( &ft );
  }
  if ( opened ) _dos_findclose( &ft );
  if ( rmdir( path ) ) {
    setError( "Cannot remove %s", path );
    rc = -1;
  }
  return rc;
}


/* ---------------------------------------------------------------- network */

static int startNet( void ) {
  if ( NetUp ) return 0;
  const char *err = netStart( );
  if ( err ) {
    setError( "%s", err );
    return -1;
  }
  NetUp = 1;
  progress( "Resolving %s", CfgServer );
  if ( netResolve( CfgServer, ServerIp ) ) {
    NetUp = 0;
    netStop( );
    setError( "Cannot resolve %s", CfgServer );
    return -1;
  }
  return 0;
}

static void stopNet( void ) {
  if ( NetUp ) netStop( );
  NetUp = 0;
}

static unsigned long elapsedMs( unsigned long start ) {
  return nowMs( ) - start;
}

static int ctrlReadLine( char *out, int size ) {
  int len = 0;
  unsigned long start = nowMs( );
  while ( 1 ) {
    if ( CtrlRecvPos < CtrlRecvLen ) {
      char c = CtrlRecv[CtrlRecvPos++];
      if ( c == '\n' ) {
        if ( len > 0 && out[len - 1] == '\r' ) len--;
        out[len] = 0;
        return 0;
      }
      if ( len < size - 1 ) out[len++] = c;
      continue;
    }
    if ( Interrupted ) {
      setError( "Interrupted" );
      return -1;
    }
    int n = netRecv( Ctrl, CtrlRecv, sizeof( CtrlRecv ) );
    if ( n == -1 ) {
      setError( "Connection error" );
      return -1;
    }
    if ( n == -2 ) {
      setError( "Server closed the connection" );
      return -1;
    }
    if ( n > 0 ) {
      CtrlRecvLen = n;
      CtrlRecvPos = 0;
      continue;
    }
    if ( elapsedMs( start ) > REPLY_TIMEOUT ) {
      setError( "Server does not answer" );
      return -1;
    }
  }
}

static int ftpReply( void ) {
  if ( ctrlReadLine( Reply, sizeof( Reply ) ) ) return -1;
  int code = atoi( Reply );
  if ( strlen( Reply ) >= 4 && Reply[3] == '-' ) {
    char first[4];
    memcpy( first, Reply, 3 );
    first[3] = 0;
    do {
      if ( ctrlReadLine( Reply, sizeof( Reply ) ) ) return -1;
    } while ( !( strncmp( Reply, first, 3 ) == 0 && Reply[3] == ' ' ) );
  }
  return code;
}

static int ftpSend( const char *fmt, ... ) {
  char buf[200];
  va_list ap;
  va_start( ap, fmt );
  vsprintf( buf, fmt, ap );
  va_end( ap );
  strcat( buf, "\r\n" );

  unsigned len = strlen( buf ), sent = 0;
  unsigned long start = nowMs( );
  while ( sent < len ) {
    int n = netSend( Ctrl, buf + sent, len - sent );
    if ( n < 0 ) {
      setError( "Connection error" );
      return -1;
    }
    sent += n;
    if ( sent < len ) {
      if ( elapsedMs( start ) > REPLY_TIMEOUT ) {
        setError( "Cannot send to server" );
        return -1;
      }
      netIdle( );
    }
  }
  return 0;
}

static int ftpCmd( const char *fmt, ... ) {
  char buf[200];
  va_list ap;
  va_start( ap, fmt );
  vsprintf( buf, fmt, ap );
  va_end( ap );
  if ( ftpSend( "%s", buf ) ) return -1;
  return ftpReply( );
}

static void closeHandle( int *h ) {
  if ( *h >= 0 ) netClose( *h );
  *h = -1;
}

static void ftpClose( void ) {
  if ( Ctrl >= 0 ) {
    if ( ftpSend( "QUIT" ) == 0 ) ftpReply( );
  }
  closeHandle( &Data );
  closeHandle( &Ctrl );
}

/* Three tries: on DOS a local port from an earlier run may still be in use. */
static int connectTo( unsigned port, unsigned recvSize ) {
  for ( int tries = 0; tries < 3 && !Interrupted; tries++ ) {
    int h = netConnect( ServerIp, port, recvSize );
    if ( h >= 0 ) return h;
  }
  return -1;
}

static int ftpOpen( void ) {
  if ( startNet( ) ) return -1;
  progress( "Connecting to %s", CfgServer );
  CtrlRecvLen = CtrlRecvPos = 0;
  Ctrl = connectTo( CfgPort, CTRL_RECV_SIZE );
  if ( Ctrl < 0 ) {
    setError( "Cannot connect to %s:%u", CfgServer, CfgPort );
    return -1;
  }
  if ( ftpReply( ) != 220 ) goto fail;
  {
    int code = ftpCmd( "USER %s", CfgUser );
    if ( code == 331 ) code = ftpCmd( "PASS %s", CfgPass );
    if ( code != 230 ) {
      setError( "Login failed: %s", Reply );
      goto fail;
    }
  }
  if ( ftpCmd( "TYPE I" ) != 200 ) {
    setError( "TYPE I failed: %s", Reply );
    goto fail;
  }
  return 0;

fail:
  if ( LastError[0] == 0 ) setError( "FTP error: %s", Reply );
  ftpClose( );
  return -1;
}

/* The data port is taken from the PASV reply, the address is the server's own: the
   reply's address is often an internal one behind NAT. */
static int ftpOpenData( void ) {
  int code = ftpCmd( "PASV" );
  if ( code != 227 ) {
    if ( code > 0 ) setError( "PASV failed: %s", Reply );
    return -1;
  }
  char *p = strchr( Reply, '(' );
  if ( p == NULL ) {
    p = Reply + 3;
    while ( *p && ( *p < '0' || *p > '9' ) ) p++;
  }
  else p++;
  unsigned a, b, c, d, hi, lo;
  if ( sscanf( p, "%u,%u,%u,%u,%u,%u", &a, &b, &c, &d, &hi, &lo ) != 6 ) {
    setError( "Bad PASV reply: %s", Reply );
    return -1;
  }
  Data = connectTo( ( hi << 8 ) | lo, DATA_RECV_SIZE );
  if ( Data < 0 ) {
    setError( "Data connection failed" );
    return -1;
  }
  return 0;
}

struct Sink {
  FILE *file;
  char *mem;
  uint16_t memSize;
  uint16_t memLen;
  uint32_t total;
  uint32_t crc;
  const char *label;
};

static int sinkWrite( Sink *s, char *buf, unsigned len ) {
  s->total += len;
  if ( s->file ) {
    s->crc = crcUpdate( s->crc, (uint8_t *)buf, len );
    if ( fwrite( buf, 1, len, s->file ) != len ) {
      setError( "Disk full?" );
      return -1;
    }
  }
  else {
    uint16_t room = s->memSize - 1 - s->memLen;
    if ( len > room ) len = room;
    memcpy( s->mem + s->memLen, buf, len );
    s->memLen += len;
    s->mem[s->memLen] = 0;
  }
  return 0;
}

/* Returns 0 when done, the reply code when the server refused (e.g. 550), -1 on error. */
static int ftpTransfer( Sink *sink, const char *fmt, const char *arg ) {
  if ( ftpOpenData( ) ) return -1;
  int code = ftpCmd( fmt, arg );
  if ( code != 150 && code != 125 ) {
    closeHandle( &Data );
    return code < 0 ? -1 : code;
  }

  unsigned long last = nowMs( );
  unsigned long shown = last;
  int rc = 0;
  while ( 1 ) {
    if ( Interrupted ) {
      setError( "Interrupted" );
      rc = -1;
      break;
    }
    int n = netRecv( Data, XferBuf, sizeof( XferBuf ) );
    if ( n == -1 ) {
      setError( "Data connection error" );
      rc = -1;
      break;
    }
    if ( n == -2 ) break;
    if ( n > 0 ) {
      if ( sinkWrite( sink, XferBuf, n ) ) {
        rc = -1;
        break;
      }
      last = nowMs( );
      if ( sink->label && last - shown > 500 ) {
        progress( "%s  %lu bytes", sink->label, sink->total );
        shown = last;
      }
      continue;
    }
    if ( elapsedMs( last ) > DATA_TIMEOUT ) {
      setError( "Transfer timed out" );
      rc = -1;
      break;
    }
  }
  closeHandle( &Data );
  if ( rc ) return -1;
  code = ftpReply( );
  if ( code != 226 && code != 250 ) {
    if ( code > 0 ) setError( "Transfer failed: %s", Reply );
    return -1;
  }
  return 0;
}

/* NLST of a directory into buf as NUL-separated base names; returns the count or -1. */
static int ftpList( const char *path, char *buf, uint16_t size ) {
  int code = ftpCmd( "CWD %s", path );
  if ( code != 250 ) {
    if ( code > 0 ) setError( "No folder %s on the server", path );
    return -1;
  }
  Sink s;
  memset( &s, 0, sizeof( s ) );
  s.mem = buf;
  s.memSize = size;
  buf[0] = 0;
  code = ftpTransfer( &s, "NLST", "" );
  if ( code == 450 || code == 550 ) return 0;
  if ( code ) {
    if ( code > 0 ) setError( "Listing failed: %s", Reply );
    return -1;
  }

  int count = 0;
  char *out = buf;
  char *line = buf;
  while ( *line ) {
    char *next = strchr( line, '\n' );
    if ( next ) *next++ = 0;
    else next = line + strlen( line );
    char *name = trim( line );
    char *slash = strrchr( name, '/' );
    if ( slash ) name = slash + 1;
    if ( *name && strcmp( name, "." ) != 0 && strcmp( name, ".." ) != 0 ) {
      memmove( out, name, strlen( name ) + 1 );
      out += strlen( out ) + 1;
      count++;
    }
    line = next;
  }
  *out = 0;
  return count;
}

static int ftpGetMem( const char *path, char *buf, uint16_t size ) {
  Sink s;
  memset( &s, 0, sizeof( s ) );
  s.mem = buf;
  s.memSize = size;
  buf[0] = 0;
  return ftpTransfer( &s, "RETR %s", path );
}

/* Downloads rpath to lpath; *crc and *size get what arrived. */
static int ftpGetFile( const char *rpath, const char *lpath, const char *label, uint32_t *crc, uint32_t *size ) {
  _dos_setfileattr( lpath, _A_NORMAL );
  Sink s;
  memset( &s, 0, sizeof( s ) );
  s.file = fopen( lpath, "wb" );
  s.label = label;
  if ( s.file == NULL ) {
    setError( "Cannot write %s", lpath );
    return -1;
  }
  progress( "%s", label );
  int rc = ftpTransfer( &s, "RETR %s", rpath );
  if ( fclose( s.file ) && rc == 0 ) {
    setError( "Cannot write %s (disk full?)", lpath );
    rc = -1;
  }
  if ( rc ) {
    if ( rc > 0 ) setError( "Cannot download %s: %s", rpath, Reply );
    unlink( lpath );
    return -1;
  }
  *crc = s.crc;
  *size = s.total;
  return 0;
}


/* ---------------------------------------------------------------- catalog */

static int cmpProgs( const void *a, const void *b ) {
  const Program *x = (const Program *)a, *y = (const Program *)b;
  return stricmp( x->name[0] ? x->name : x->dir, y->name[0] ? y->name : y->dir );
}

static void addLocalOnly( void ) {
  char pattern[128], ini[128];
  struct find_t ft;
  joinLocal( pattern, CfgDest, "*.*" );
  unsigned more = _dos_findfirst( pattern, _A_SUBDIR, &ft );
  int opened = ( more == 0 );
  while ( more == 0 && ProgCount < MAX_PROGS ) {
    if ( ( ft.attrib & _A_SUBDIR ) && ft.name[0] != '.' ) {
      joinLocal( ini, CfgDest, ft.name );
      joinLocal( ini, ini, "INFO.INI" );
      int known = 0;
      for ( int i = 0; i < ProgCount; i++ ) {
        if ( stricmp( Progs[i].dir, ft.name ) == 0 ) known = 1;
      }
      if ( !known && access( ini, 0 ) == 0 ) {
        Program *p = &Progs[ProgCount++];
        memset( p, 0, sizeof( *p ) );
        copyStr( p->dir, ft.name, sizeof( p->dir ) );
        readLocal( p );
      }
    }
    more = _dos_findnext( &ft );
  }
  if ( opened ) _dos_findclose( &ft );
}

static int loadCatalog( void ) {
  static char list[LIST_BUF_SIZE];
  static char ini[INI_BUF_SIZE];
  int rc = 0;

  ProgCount = 0;
  LastError[0] = 0;
  if ( ftpOpen( ) == 0 ) {
    int count = ftpList( CfgRoot, list, sizeof( list ) );
    if ( count < 0 ) rc = -1;
    char *name = list;
    for ( int i = 0; i < count && ProgCount < MAX_PROGS; i++, name += strlen( name ) + 1 ) {
      if ( !isDosName( name ) || strchr( name, '.' ) || stricmp( name, PlatOtherFolder ) == 0 ) continue;
      char path[160], file[160];
      joinRemote( path, CfgRoot, name );
      joinRemote( file, path, "INFO.INI" );
      progress( "Reading %s", file );
      int code = ftpGetMem( file, ini, sizeof( ini ) );
      if ( code > 0 ) continue;
      if ( code < 0 ) {
        rc = -1;
        break;
      }
      Program *p = &Progs[ProgCount++];
      memset( p, 0, sizeof( *p ) );
      copyStr( p->dir, name, sizeof( p->dir ) );
      strupr( p->dir );
      parseIni( ini, p, 1 );
      if ( !platAccepts( p->platform ) ) {
        ProgCount--;
        continue;
      }
      if ( p->name[0] == 0 ) strcpy( p->name, p->dir );
      p->onServer = 1;
      readLocal( p );
    }
    ftpClose( );
  }
  else rc = -1;

  addLocalOnly( );
  qsort( Progs, ProgCount, sizeof( Program ), cmpProgs );
  return rc;
}

static Program *findProg( const char *dir ) {
  for ( int i = 0; i < ProgCount; i++ ) {
    if ( stricmp( Progs[i].dir, dir ) == 0 ) return &Progs[i];
  }
  return NULL;
}


/* ---------------------------------------------------------------- install / remove */

static char *Manifest;           /* the server's FILES.LST: "crc32 size path" per line */
static uint8_t SelfDeferred;     /* the running executable is replaced only on exit */

static FILE *NewList;            /* INSTALL.LST being written in the temporary folder */
static const char *InstallDir;   /* the program's folder name, for the progress line */

/* Path names compare case-insensitively, '/' and '\' alike. */
static int samePath( const char *a, const char *b ) {
  for ( ; *a && *b; a++, b++ ) {
    char x = ( *a == '/' ) ? '\\' : *a, y = ( *b == '/' ) ? '\\' : *b;
    if ( x >= 'a' && x <= 'z' ) x -= 32;
    if ( y >= 'a' && y <= 'z' ) y -= 32;
    if ( x != y ) return 0;
  }
  return *a == *b;
}

static int manifestFind( const char *rel, uint32_t *crc, uint32_t *size ) {
  if ( Manifest == NULL ) return 0;
  const char *line = Manifest;
  while ( *line ) {
    char path[128];
    unsigned long c, n;
    if ( sscanf( line, "%lx %lu %127s", &c, &n, path ) == 3 && samePath( path, rel ) ) {
      *crc = c;
      *size = n;
      return 1;
    }
    const char *next = strchr( line, '\n' );
    if ( next == NULL ) break;
    line = next + 1;
  }
  return 0;
}

static int downloadChecked( const char *r, const char *l, const char *rel ) {
  char label[80];
  uint32_t wantCrc = 0, wantSize = 0, crc, size;
  int haveCrc = manifestFind( rel, &wantCrc, &wantSize );
  int haveSize = haveCrc;
  if ( !haveSize ) {
    int code = ftpCmd( "SIZE %s", r );
    if ( code < 0 ) return -1;
    if ( code == 213 ) {
      wantSize = strtoul( Reply + 4, NULL, 10 );
      haveSize = 1;
    }
  }
  joinLocal( label, InstallDir, rel );
  if ( ftpGetFile( r, l, label, &crc, &size ) ) return -1;
  if ( haveSize && size != wantSize ) {
    setError( "%s: got %lu bytes instead of %lu", label, size, wantSize );
    return -1;
  }
  if ( haveCrc && crc != wantCrc ) {
    setError( "%s: bad checksum", label );
    return -1;
  }
  fprintf( NewList, "%s\r\n", rel );
  return 0;
}

static int copyTree( const char *rpath, const char *lpath, const char *rel, int depth ) {
  if ( depth > MAX_DEPTH ) {
    setError( "Folders nested too deep: %s", rpath );
    return -1;
  }
  if ( makeDirs( lpath ) ) return -1;

  char *list = (char *)malloc( LIST_BUF_SIZE );
  if ( list == NULL ) {
    setError( "Not enough memory" );
    return -1;
  }
  int count = ftpList( rpath, list, LIST_BUF_SIZE );
  int rc = count < 0 ? -1 : 0;

  char *name = list;
  for ( int i = 0; rc == 0 && i < count; i++, name += strlen( name ) + 1 ) {
    if ( depth == 0 && ( stricmp( name, SERVER_LIST ) == 0 || stricmp( name, LOCAL_LIST ) == 0 ||
                         ( isSelf( InstallDir ) && stricmp( name, "DOSINST.CFG" ) == 0 ) ) ) continue;
    if ( !isDosName( name ) ) {
      setError( "Not a DOS file name: %s/%s", rpath, name );
      rc = -1;
      break;
    }
    char r[160], l[128], childRel[128];
    joinRemote( r, rpath, name );
    joinLocal( l, lpath, name );
    if ( *rel ) joinLocal( childRel, rel, name );
    else strcpy( childRel, name );
    int code = ftpCmd( "CWD %s", r );
    if ( code < 0 ) rc = -1;
    else if ( code == 250 ) rc = copyTree( r, l, childRel, depth + 1 );
    else rc = downloadChecked( r, l, childRel );
  }
  free( list );
  return rc;
}

static int isSelfExe( const char *path ) {
  char exe[160], name[16];
  sprintf( name, "%s.EXE", PlatSelfFolder );
  joinLocal( exe, SelfDir, name );
  return samePath( path, exe );
}

/* Moves every file of src into dst (same drive), replacing what is there; INFO.INI of the
   top folder is left for last. */
static int moveTree( const char *src, const char *dst, int top ) {
  char pattern[128], from[128], to[128];
  struct find_t ft;
  int rc = 0;
  if ( makeDirs( dst ) ) return -1;
  joinLocal( pattern, src, "*.*" );
  unsigned more = _dos_findfirst( pattern, _A_SUBDIR | _A_HIDDEN | _A_SYSTEM | _A_RDONLY, &ft );
  int opened = ( more == 0 );
  while ( more == 0 && rc == 0 ) {
    if ( ft.name[0] != '.' && !( top && stricmp( ft.name, "INFO.INI" ) == 0 ) ) {
      joinLocal( from, src, ft.name );
      joinLocal( to, dst, ft.name );
      if ( ft.attrib & _A_SUBDIR ) rc = moveTree( from, to, 0 );
      else {
        _dos_setfileattr( to, _A_NORMAL );
        unlink( to );
        if ( rename( from, to ) ) {
          if ( isSelfExe( to ) && platDeferSelf( from, to ) == 0 ) SelfDeferred = 1;
          else {
            setError( "Cannot move %s", to );
            rc = -1;
          }
        }
      }
    }
    more = _dos_findnext( &ft );
  }
  if ( opened ) _dos_findclose( &ft );
  return rc;
}

static int listHas( const char *list, const char *rel ) {
  const char *line = list;
  while ( *line ) {
    char path[128];
    int n = 0;
    while ( line[n] && line[n] != '\r' && line[n] != '\n' && n < 127 ) {
      path[n] = line[n];
      n++;
    }
    path[n] = 0;
    if ( samePath( path, rel ) ) return 1;
    line += n;
    while ( *line == '\r' || *line == '\n' ) line++;
  }
  return 0;
}

/* Deletes the files of the old INSTALL.LST that the new one does not have, and the
   folders this leaves empty. */
static void removeStale( const char *target, const char *oldList, const char *newList ) {
  const char *line = oldList;
  while ( *line ) {
    char rel[128], path[160];
    int n = 0;
    while ( line[n] && line[n] != '\r' && line[n] != '\n' && n < 127 ) {
      rel[n] = line[n];
      n++;
    }
    rel[n] = 0;
    line += n;
    while ( *line == '\r' || *line == '\n' ) line++;
    if ( rel[0] == 0 || strstr( rel, ".." ) || listHas( newList, rel ) ) continue;
    joinLocal( path, target, rel );
    _dos_setfileattr( path, _A_NORMAL );
    unlink( path );
    char *slash;
    while ( ( slash = strrchr( path, '\\' ) ) != NULL && strlen( path ) > strlen( target ) ) {
      *slash = 0;
      if ( strlen( path ) <= strlen( target ) || rmdir( path ) ) break;
    }
  }
}

static char *readWhole( const char *path ) {
  FILE *f = fopen( path, "rb" );
  if ( f == NULL ) return NULL;
  char *buf = (char *)malloc( MANIFEST_SIZE );
  if ( buf ) {
    int n = fread( buf, 1, MANIFEST_SIZE - 1, f );
    buf[n] = 0;
  }
  fclose( f );
  return buf;
}

static int installProg( Program *p ) {
  char rpath[160], target[128], temp[128], r[160], from[128], to[128];
  int rc;
  LastError[0] = 0;

  progDir( target, p->dir );
  strcpy( temp, target );
  char *slash = strrchr( temp, '\\' );
  if ( slash == NULL ) {
    setError( "Bad folder %s", target );
    return -1;
  }
  slash[1] = 0;
  strcat( temp, TEMP_DIR );
  if ( access( temp, 0 ) == 0 ) removeTree( temp );
  if ( makeDirs( temp ) ) return -1;

  if ( ftpOpen( ) ) {
    rmdir( temp );
    return -1;
  }
  joinRemote( rpath, CfgRoot, p->dir );
  InstallDir = p->dir;

  Manifest = (char *)malloc( MANIFEST_SIZE );
  if ( Manifest == NULL ) {
    setError( "Not enough memory" );
    ftpClose( );
    return -1;
  }
  joinRemote( r, rpath, SERVER_LIST );
  rc = ftpGetMem( r, Manifest, MANIFEST_SIZE );
  if ( rc > 0 ) {
    free( Manifest );
    Manifest = NULL;
    rc = 0;
  }

  joinLocal( to, temp, LOCAL_LIST );
  NewList = rc ? NULL : fopen( to, "wb" );
  if ( rc == 0 && NewList == NULL ) {
    setError( "Cannot write %s", to );
    rc = -1;
  }
  if ( rc == 0 ) rc = copyTree( rpath, temp, "", 0 );
  if ( NewList ) fclose( NewList );
  NewList = NULL;
  ftpClose( );
  free( Manifest );
  Manifest = NULL;

  if ( rc == 0 ) {
    joinLocal( from, temp, "INFO.INI" );
    if ( access( from, 0 ) ) {
      setError( "No INFO.INI in %s on the server", p->dir );
      rc = -1;
    }
  }
  if ( rc ) {
    char keep[80];
    strcpy( keep, LastError );
    removeTree( temp );
    strcpy( LastError, keep );
    return -1;
  }

  progress( "Installing %s", p->dir );
  joinLocal( from, target, LOCAL_LIST );
  char *oldList = readWhole( from );
  joinLocal( from, temp, LOCAL_LIST );
  char *newList = readWhole( from );

  rc = moveTree( temp, target, 1 );
  if ( rc == 0 ) {
    joinLocal( from, temp, "INFO.INI" );
    joinLocal( to, target, "INFO.INI" );
    _dos_setfileattr( to, _A_NORMAL );
    unlink( to );
    if ( rename( from, to ) ) {
      setError( "Cannot move %s", to );
      rc = -1;
    }
  }
  if ( rc == 0 && oldList && newList ) removeStale( target, oldList, newList );
  free( oldList );
  free( newList );
  if ( rc == 0 ) removeTree( temp );
  readLocal( p );
  return rc;
}

static int removeProg( Program *p ) {
  char path[128];
  LastError[0] = 0;
  if ( isSelf( p->dir ) ) {
    setError( "DOSINST does not remove itself" );
    return -1;
  }
  if ( !isDosName( p->dir ) || !isInstalled( p->dir ) ) {
    setError( "%s is not installed", p->dir );
    return -1;
  }
  progDir( path, p->dir );
  int rc = removeTree( path );
  p->local[0] = 0;
  return rc;
}


/* ---------------------------------------------------------------- screen */

#define COLS 80
#define ROWS 25
#define LIST_TOP 2
#define LIST_ROWS 17

#define A_TITLE  0x1F
#define A_HEAD   0x70
#define A_TEXT   0x07
#define A_SEL    0x1F
#define A_NEW    0x0B
#define A_UPDATE 0x0E
#define A_LOCAL  0x08
#define A_DESC   0x07
#define A_STATUS 0x0F
#define A_ERROR  0x4F
#define A_KEYS   0x70

static void putText( int x, int y, const char *s, uint8_t attr, int width ) {
  scrPut( x, y, s, attr, width );
}

static void putf( int x, int y, uint8_t attr, int width, const char *fmt, ... ) {
  char buf[160];
  va_list ap;
  va_start( ap, fmt );
  vsprintf( buf, fmt, ap );
  va_end( ap );
  putText( x, y, buf, attr, width );
}

static void status( const char *msg, uint8_t attr ) {
  putText( 0, ROWS - 2, msg, attr, COLS );
}

static void progress( const char *fmt, ... ) {
  char buf[160];
  va_list ap;
  va_start( ap, fmt );
  vsprintf( buf, fmt, ap );
  va_end( ap );
  if ( Interactive ) {
    char line[COLS + 1];
    sprintf( line, " %.78s", buf );
    status( line, A_STATUS );
  }
  else if ( strstr( buf, " bytes" ) == NULL ) printf( "%s\n", buf );
}

static void drawDesc( Program *p ) {
  const char *s = p ? p->desc : "";
  for ( int row = 0; row < 3; row++ ) {
    char line[COLS];
    int len = strlen( s );
    int take = len > 78 ? 78 : len;
    if ( len > 78 ) {
      int cut = take;
      while ( cut > 0 && s[cut] != ' ' ) cut--;
      if ( cut > 0 ) take = cut;
    }
    memcpy( line, s, take );
    line[take] = 0;
    putf( 0, LIST_TOP + LIST_ROWS + 1 + row, A_DESC, COLS, " %s", line );
    s += take;
    while ( *s == ' ' ) s++;
  }
}

static void drawScreen( int sel, int top ) {
  putf( 0, 0, A_TITLE, COLS, " %s %s  -  %s:%u%s  ->  %s", PlatSelfFolder, VERSION_STR, CfgServer, CfgPort, CfgRoot, CfgDest );
  putf( 0, 1, A_HEAD, COLS, " %-34s %-9s %-11s %-11s %s", "Program", "Folder", "Server", "Installed", "Status" );
  for ( int row = 0; row < LIST_ROWS; row++ ) {
    int i = top + row;
    if ( i >= ProgCount ) {
      putText( 0, LIST_TOP + row, "", A_TEXT, COLS );
      continue;
    }
    Program *p = &Progs[i];
    Status st = statusOf( p );
    uint8_t attr = A_TEXT;
    if ( st == ST_NEW ) attr = A_NEW;
    else if ( st == ST_UPDATE ) attr = A_UPDATE;
    else if ( st == ST_LOCAL ) attr = A_LOCAL;
    if ( i == sel ) attr = A_SEL;
    putf( 0, LIST_TOP + row, attr, COLS, " %-34.34s %-9s %-11.11s %-11.11s %s",
          p->name[0] ? p->name : p->dir, p->dir, p->onServer ? p->version : "-",
          p->local[0] ? p->local : "-", StatusText[st] );
  }
  putText( 0, LIST_TOP + LIST_ROWS, "", A_HEAD, COLS );
  if ( ProgCount > LIST_ROWS ) {
    putf( 66, LIST_TOP + LIST_ROWS, A_HEAD, 14, "%3d/%-3d", sel + 1, ProgCount );
  }
  drawDesc( ProgCount ? &Progs[sel] : NULL );
  putText( 0, ROWS - 1, " Enter Install/Update   Del Remove   F5 Refresh   Esc Quit", A_KEYS, COLS );
}

#ifdef TEST
/* Test build: keys come from TESTKEYS (hex scan codes, e.g. "5000 1C0D"); when they run
   out, the screen is saved to SCREEN.BIN in the current folder and Esc is returned. */
static uint16_t testKey( void ) {
  static char *next = NULL;
  if ( next == NULL ) next = getenv( "TESTKEYS" );
  if ( next ) {
    while ( *next == ' ' ) next++;
    if ( *next ) return (uint16_t)strtoul( next, &next, 16 );
  }
  scrDump( "SCREEN.BIN" );
  return 0x011B;
}
#endif

static uint16_t waitKey( void ) {
#ifdef TEST
  return testKey( );
#else
  while ( !keyReady( ) ) netIdle( );
  return keyRead( );
#endif
}

static void showResult( int rc, const char *ok ) {
  char line[COLS + 1];
  if ( rc ) {
    sprintf( line, " Error: %.70s", LastError[0] ? LastError : "failed" );
    status( line, A_ERROR );
  }
  else {
    sprintf( line, " %.78s", ok );
    status( line, A_STATUS );
  }
}

static void runMenu( void ) {
  int sel = 0, top = 0;
  char msg[COLS + 1];

  Interactive = 1;
  scrInit( );
  drawScreen( sel, top );
  progress( "Loading the program list..." );
  int rc = loadCatalog( );
  drawScreen( sel, top );
  if ( rc ) showResult( rc, "" );
  else {
    sprintf( msg, "%d programs", ProgCount );
    showResult( 0, msg );
  }

  while ( 1 ) {
    Interrupted = 0;
    uint16_t key = waitKey( );
    uint8_t ch = key & 0xFF, scan = key >> 8;
    int oldSel = sel;

    if ( ch == 27 || ch == 'q' || ch == 'Q' ) break;
    else if ( ch == 0 || ch == 0xE0 ) {
      if ( scan == 0x48 ) sel--;
      else if ( scan == 0x50 ) sel++;
      else if ( scan == 0x49 ) sel -= LIST_ROWS - 1;
      else if ( scan == 0x51 ) sel += LIST_ROWS - 1;
      else if ( scan == 0x47 ) sel = 0;
      else if ( scan == 0x4F ) sel = ProgCount - 1;
      else if ( scan == 0x3F ) {
        progress( "Loading the program list..." );
        rc = loadCatalog( );
        sel = top = 0;
        drawScreen( sel, top );
        sprintf( msg, "%d programs", ProgCount );
        showResult( rc, msg );
        continue;
      }
      else if ( scan == 0x53 && ProgCount ) {
        Program *p = &Progs[sel];
        if ( p->local[0] == 0 ) {
          status( " Not installed.", A_STATUS );
          continue;
        }
        sprintf( msg, " Remove %s from %s\\%s? (Y/N)", p->name, CfgDest, p->dir );
        status( msg, A_ERROR );
        uint8_t answer = waitKey( ) & 0xFF;
        if ( answer == 'y' || answer == 'Y' ) {
          char dir[13];
          strcpy( dir, p->dir );
          rc = removeProg( p );
          if ( !p->onServer && rc == 0 ) {
            memmove( p, p + 1, ( ProgCount - sel - 1 ) * sizeof( Program ) );
            ProgCount--;
          }
          if ( sel >= ProgCount ) sel = ProgCount - 1;
          if ( sel < 0 ) sel = 0;
          drawScreen( sel, top );
          sprintf( msg, "Removed %s", dir );
          showResult( rc, msg );
        }
        else status( "", A_STATUS );
        continue;
      }
    }
    else if ( ch == 13 && ProgCount ) {
      Program *p = &Progs[sel];
      if ( !p->onServer ) {
        status( " This program is not on the server.", A_STATUS );
        continue;
      }
      int update = p->local[0] != 0;
      rc = installProg( p );
      drawScreen( sel, top );
      sprintf( msg, "%s %s %s%s", update ? "Updated" : "Installed", p->name, p->version,
               isSelf( p->dir ) ? " - restart DOSINST to use it" : "" );
      showResult( rc, msg );
      continue;
    }

    if ( sel >= ProgCount ) sel = ProgCount - 1;
    if ( sel < 0 ) sel = 0;
    if ( sel < top ) top = sel;
    if ( sel >= top + LIST_ROWS ) top = sel - LIST_ROWS + 1;
    if ( sel != oldSel ) drawScreen( sel, top );
  }
  scrDone( );
}


/* ---------------------------------------------------------------- command line */

static int cmdList( void ) {
  int rc = loadCatalog( );
  if ( rc ) printf( "Error: %s\n", LastError );
  for ( int i = 0; i < ProgCount; i++ ) {
    Program *p = &Progs[i];
    printf( "%-8s  %-30.30s  %-10s  %-10s  %s\n", p->dir, p->name, p->onServer ? p->version : "-",
            p->local[0] ? p->local : "-", StatusText[statusOf( p )] );
  }
  return rc ? 1 : 0;
}

static int cmdInstall( const char *dir ) {
  if ( loadCatalog( ) ) {
    printf( "Error: %s\n", LastError );
    return 1;
  }
  Program *p = findProg( dir );
  if ( p == NULL || !p->onServer ) {
    printf( "No program %s on the server\n", dir );
    return 1;
  }
  if ( installProg( p ) ) {
    printf( "Error: %s\n", LastError );
    return 1;
  }
  char where[128];
  progDir( where, p->dir );
  printf( "Installed %s %s to %s\n", p->name, p->version, where );
  return 0;
}

static int cmdRemove( const char *dir ) {
  Program p;
  memset( &p, 0, sizeof( p ) );
  copyStr( p.dir, dir, sizeof( p.dir ) );
  if ( removeProg( &p ) ) {
    printf( "Error: %s\n", LastError );
    return 1;
  }
  char where[128];
  progDir( where, dir );
  printf( "Removed %s\n", where );
  return 0;
}

static void usage( void ) {
  const char *me = PlatSelfFolder;
  printf( "%s " VERSION_STR " - install programs from an FTP server\n\n"
          "  %-8s                 menu\n"
          "  %-8s LIST            list the programs\n"
          "  %-8s INSTALL folder  install or update a program\n"
          "  %-8s REMOVE folder   remove an installed program\n\n"
          "Settings are in DOSINST.CFG next to %s.EXE.\n", me, me, me, me, me, me );
}

int main( int argc, char *argv[] ) {
  if ( platStartup( argc, argv ) ) return 0;
  if ( argc > 1 && ( strcmp( argv[1], "/?" ) == 0 || stricmp( argv[1], "-h" ) == 0 ) ) {
    usage( );
    return 0;
  }
  platExeDir( argv[0], SelfDir, sizeof( SelfDir ) );
  if ( loadConfig( ) ) return 1;
  crcInit( );

  Progs = (Program *)malloc( MAX_PROGS * sizeof( Program ) );
  if ( Progs == NULL ) {
    puts( "Not enough memory" );
    return 1;
  }

  int rc = 0;
  if ( argc == 1 ) runMenu( );
  else if ( stricmp( argv[1], "LIST" ) == 0 ) rc = cmdList( );
  else if ( stricmp( argv[1], "INSTALL" ) == 0 && argc == 3 ) rc = cmdInstall( argv[2] );
  else if ( stricmp( argv[1], "REMOVE" ) == 0 && argc == 3 ) rc = cmdRemove( argv[2] );
  else {
    usage( );
    rc = 1;
  }
  stopNet( );
  if ( SelfDeferred ) platFinishSelf( );
  return rc;
}
