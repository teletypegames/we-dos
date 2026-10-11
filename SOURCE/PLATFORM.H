/*
   What DOSINST needs from the machine it runs on. DOSINST.CPP is the same for both
   builds; PLATDOS.CPP implements this for DOS (mTCP, video memory, BIOS keyboard) and
   PLATW32.CPP for Win32 (Winsock, console). Only plain C types here: the DOS side also
   includes mTCP's types.h, whose uint16_t is not the one of <stdint.h>.
*/

#ifndef PLATFORM_H
#define PLATFORM_H

/* "DOS" or "WIN32": the build's own value of PLATFORM= in INFO.INI. */
extern const char *PlatName;
/* The store folder of this build of DOSINST, which it installs into its own folder, and
   the folder of the other build, which it does not list. */
extern const char *PlatSelfFolder;
extern const char *PlatOtherFolder;

/* Set by Ctrl+Break / Ctrl+C; the long loops check it. */
extern volatile int Interrupted;

/* Whether a program with this PLATFORM= value runs here (empty: everywhere). */
int platAccepts( const char *platform );

/* The folder of the running executable, without a trailing backslash. */
void platExeDir( const char *argv0, char *out, int size );

/* Start-up work of the platform: returns 1 when the process was only started to finish a
   self update (see platDeferSelf) and has to exit now. */
int platStartup( int argc, char *argv[] );

/* The running executable cannot be replaced (Windows): move the new one in under another
   name instead and replace the executable once DOSINST has exited (platFinishSelf, called
   after a successful install). Returns 0, or -1 where this is not possible. */
int platDeferSelf( const char *from, const char *to );
void platFinishSelf( void );

/* Network. netStart returns NULL or an error text; a handle is >= 0. netRecv returns the
   bytes read, 0 when nothing has arrived yet, -1 on an error and -2 when the other side
   closed the connection and everything has been read. */
const char *netStart( void );
void netStop( void );
int  netResolve( const char *host, unsigned char ip[4] );
int  netConnect( const unsigned char ip[4], unsigned port, unsigned recvSize );
int  netSend( int h, const char *buf, unsigned len );
int  netRecv( int h, char *buf, unsigned len );
void netClose( int h );
void netIdle( void );

/* Milliseconds from an arbitrary start. */
unsigned long nowMs( void );

/* An 80x25 text screen with PC attributes, and the keyboard as BIOS codes
   (scan code << 8 | ASCII). */
void scrInit( void );
void scrDone( void );
void scrPut( int x, int y, const char *s, unsigned char attr, int width );
int  keyReady( void );
unsigned keyRead( void );
/* Test builds: saves the screen as 80x25 character/attribute pairs. */
void scrDump( const char *file );

#endif
