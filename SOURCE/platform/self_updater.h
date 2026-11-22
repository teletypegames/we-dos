/*
   Replacing the running executable. DOS simply overwrites it; Windows locks it, so the
   new one waits under another name until WEDOS has exited.
*/

#ifndef WEDOS_PLATFORM_SELF_UPDATER_H
#define WEDOS_PLATFORM_SELF_UPDATER_H

class SelfUpdater {
public:
  /* At the start: true when this process was only started to complete an update, and
     has to exit now. */
  virtual bool completePending( int argc, char *argv[] ) = 0;
  /* The executable at to cannot be replaced now: from replaces it once WEDOS has
     exited. false where this is not possible. */
  virtual bool replaceLater( const char *from, const char *to ) = 0;
  /* At the end: starts what replaceLater arranged. */
  virtual void finish() = 0;
};

#endif
