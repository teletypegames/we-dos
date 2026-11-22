/*
   WEDOS.CFG next to the executable: the server and where programs go.
*/

#ifndef WEDOS_MODEL_CONFIG_H
#define WEDOS_MODEL_CONFIG_H

static const char ConfigFile[] = "WEDOS.CFG";
/* The settings file of the former name, adopted when WEDOS.CFG is missing. */
static const char FormerConfigFile[] = "DOSINST.CFG";

struct Config {
  char server[80];
  unsigned port;
  char user[40];
  char password[40];
  char root[80]; /* the store's folder on the server */
  char dest[64]; /* programs are installed to DEST\<folder> */

  Config();
  /* SERVER= ... lines; the defaults stay for what is missing. */
  void read( const char *ini );
};

#endif
