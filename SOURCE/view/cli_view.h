/*
   The command line output. As the Progress of the operations it prints what they do,
   but not the byte counts of the downloads.
*/

#ifndef WEDOS_VIEW_CLI_VIEW_H
#define WEDOS_VIEW_CLI_VIEW_H

#include "../lib/doslib/core/progress.h"

class Error;
class ProgramList;
class TextOutput;
struct BuildProfile;
struct Program;

class CliView : public Progress {
public:
  explicit CliView( TextOutput &out );
  void report( const char *text );
  void printList( ProgramList &programs );
  void printError( const Error &error );
  void printMessage( const char *text );
  void printNotInStore( const char *dir );
  void printInstalled( const Program &program, const char *where );
  void printRemoved( const char *where );
  void printUsage( const BuildProfile &profile );

private:
  TextOutput &out_;
};

#endif
