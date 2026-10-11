/*
   DOSINST without its platform: main_dos.cpp and main_win32.cpp give it the machine,
   this puts the layers together and runs the menu or a command.
*/

#ifndef DOSINST_APP_DOSINST_H
#define DOSINST_APP_DOSINST_H

class Clock;
class FileSystem;
class Idle;
class Keyboard;
class Network;
class Screen;
class SelfUpdater;
class TextOutput;
struct BuildProfile;

struct Machine {
  Network &network;
  Clock &clock;
  FileSystem &fs;
  Screen &screen;
  Keyboard &keyboard;
  SelfUpdater &updater;
  TextOutput &out;
  const BuildProfile &profile;
  const char *selfDir; /* the folder of the executable */
};

int runDosinst( Machine &machine, int argc, char *argv[] );

#endif
