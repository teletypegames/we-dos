/*
   DOSINST on DOS: mTCP over a packet driver, the screen in video memory, the BIOS
   keyboard. See PLATFORM.H.
*/

#include <dos.h>
#include <direct.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "types.h"
#include "trace.h"
#include "utils.h"
#include "packet.h"
#include "arp.h"
#include "udp.h"
#include "dns.h"
#include "tcp.h"
#include "tcpsockm.h"
#include "timer.h"

#include "PLATFORM.H"

const char *PlatName = "DOS";
const char *PlatSelfFolder = "DOSINST";
const char *PlatOtherFolder = "DOSINSTW";

volatile int Interrupted = 0;

void __interrupt __far ctrlBreakHandler( ) { Interrupted = 1; }
void __interrupt __far ctrlCHandler( ) { }

int platAccepts( const char *platform ) {
  return *platform == 0 || stricmp( platform, "DOS" ) == 0;
}

void platExeDir( const char *argv0, char *out, int size ) {
  if ( strchr( argv0, '\\' ) ) {
    strncpy( out, argv0, size - 1 );
    out[size - 1] = 0;
    *strrchr( out, '\\' ) = 0;
  }
  else getcwd( out, size );
  int len = strlen( out );
  if ( len > 3 && out[len - 1] == '\\' ) out[len - 1] = 0;
  if ( len == 2 ) strcat( out, "\\" );
}


/* DOS does not lock the running executable: it is simply overwritten. */
int platStartup( int argc, char *argv[] ) {
  (void)argc;
  (void)argv;
  return 0;
}

int platDeferSelf( const char *from, const char *to ) {
  (void)from;
  (void)to;
  return -1;
}

void platFinishSelf( void ) {
}


/* ---------------------------------------------------------------- network */

#define MAX_HANDLES 2

static TcpSocket *Sockets[MAX_HANDLES];
static uint8_t StackUp = 0;
static uint16_t NextPort;

const char *netStart( void ) {
  if ( StackUp ) return NULL;
  if ( Utils::parseEnv( ) != 0 ) return "mTCP is not set up (MTCPCFG)";
  if ( Utils::initStack( MAX_HANDLES, TCP_SOCKET_RING_SIZE, ctrlBreakHandler, ctrlCHandler ) ) {
    return "Cannot start TCP/IP (packet driver loaded?)";
  }
  StackUp = 1;
  srand( (unsigned)time( NULL ) ^ *(uint16_t __far *)MK_FP( 0x40, 0x6C ) );
  NextPort = 2048 + ( rand( ) % 20000 );
  return NULL;
}

void netStop( void ) {
  if ( StackUp ) Utils::endStack( );
  StackUp = 0;
}

int netResolve( const char *host, unsigned char ip[4] ) {
  IpAddr_t addr;
  if ( Dns::resolve( (char *)host, addr, 1 ) < 0 ) return -1;
  while ( !Interrupted && Dns::isQueryPending( ) ) {
    Utils::processPackets( );
    Dns::drivePendingQuery( );
  }
  if ( Dns::resolve( (char *)host, addr, 0 ) != 0 ) return -1;
  memcpy( ip, addr, 4 );
  return 0;
}

/* A new local port for every connection: a port from an earlier run may still be in use. */
int netConnect( const unsigned char ip[4], unsigned port, unsigned recvSize ) {
  int h;
  for ( h = 0; h < MAX_HANDLES && Sockets[h]; h++ );
  if ( h == MAX_HANDLES ) return -1;
  IpAddr_t addr;
  memcpy( addr, ip, 4 );
  TcpSocket *s = TcpSocketMgr::getSocket( );
  if ( s == NULL ) return -1;
  if ( s->setRecvBuffer( recvSize > 16384u ? 16384u : recvSize ) ) {
    TcpSocketMgr::freeSocket( s );
    return -1;
  }
  uint16_t local = NextPort;
  NextPort = ( NextPort >= 30000 ) ? 2048 : NextPort + 1;
  if ( s->connect( local, addr, port, 10000 ) ) {
    TcpSocketMgr::freeSocket( s );
    return -1;
  }
  Sockets[h] = s;
  return h;
}

int netSend( int h, const char *buf, unsigned len ) {
  int16_t n = Sockets[h]->send( (uint8_t *)buf, len );
  Utils::processPackets( );
  return n < 0 ? -1 : n;
}

int netRecv( int h, char *buf, unsigned len ) {
  Utils::processPackets( );
  int16_t n = Sockets[h]->recv( (uint8_t *)buf, len );
  if ( n < 0 ) return -1;
  if ( n > 0 ) return n;
  return Sockets[h]->isRemoteClosed( ) ? -2 : 0;
}

void netClose( int h ) {
  if ( h < 0 || h >= MAX_HANDLES || Sockets[h] == NULL ) return;
  Sockets[h]->close( );
  TcpSocketMgr::freeSocket( Sockets[h] );
  Sockets[h] = NULL;
}

void netIdle( void ) {
  if ( StackUp ) Utils::processPackets( );
}

unsigned long nowMs( void ) {
  return TIMER_GET_CURRENT( ) * TIMER_TICK_LEN;
}


/* ---------------------------------------------------------------- screen */

#define COLS 80
#define ROWS 25

static uint16_t __far *Video;
static uint8_t Mono = 0;

void scrInit( void ) {
  union REGS r;
  r.h.ah = 0x0F;
  int86( 0x10, &r, &r );
  Mono = ( r.h.al == 7 );
  Video = (uint16_t __far *)MK_FP( Mono ? 0xB000 : 0xB800, 0 );
  r.h.ah = 0x01;
  r.w.cx = 0x2000;
  int86( 0x10, &r, &r );
}

void scrDone( void ) {
  union REGS r;
  for ( int y = 0; y < ROWS; y++ ) scrPut( 0, y, "", 0x07, COLS );
  r.h.ah = 0x01;
  r.w.cx = Mono ? 0x0B0C : 0x0607;
  int86( 0x10, &r, &r );
  r.h.ah = 0x02;
  r.h.bh = 0;
  r.w.dx = 0;
  int86( 0x10, &r, &r );
}

/* On a monochrome card the blue bars become inverse and everything else normal text. */
void scrPut( int x, int y, const char *s, unsigned char attr, int width ) {
  if ( Mono ) attr = ( ( attr & 0xF0 ) && attr != 0x0F ) ? 0x70 : 0x07;
  uint16_t __far *v = Video + y * COLS + x;
  for ( int i = 0; i < width && x + i < COLS; i++ ) {
    char c = *s ? *s++ : ' ';
    v[i] = ( (uint16_t)attr << 8 ) | (uint8_t)c;
  }
}

int keyReady( void ) {
  return biosIsKeyReady( );
}

unsigned keyRead( void ) {
  return biosKeyRead( );
}

void scrDump( const char *file ) {
  FILE *f = fopen( file, "wb" );
  if ( f == NULL ) return;
  for ( int i = 0; i < ROWS * COLS; i++ ) fwrite( (void __far *)( Video + i ), 2, 1, f );
  fclose( f );
}
