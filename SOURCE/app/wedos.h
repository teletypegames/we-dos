/*
   WEDOS without its platform: main_wedos.cpp and main_wedosw.cpp give it the machine,
   this puts the layers together and runs the menu or a command.
*/

#ifndef WEDOS_APP_WEDOS_H
#define WEDOS_APP_WEDOS_H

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

int runWedos( Machine &machine, int argc, char *argv[] );

#endif
