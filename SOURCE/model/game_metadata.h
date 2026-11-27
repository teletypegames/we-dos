/*
   METADATA.INI in an installed program's folder, the file GMENU lists a game folder by:
   WEDOS writes it from the INFO.INI it installed, so that a store folder shows up in GMENU
   with its name, genre, year and description:

     ; Written by WEDOS from INFO.INI
     [GAME]
     NAME=...
     GENRE=...
     YEAR=...
     DESCRIPTION=...

   CR LF line ends; a key without a value in INFO.INI is left out; a '\' of the
   description is doubled, as GMENU reads "\n" and "\\" there. A METADATA.INI that does not
   start with the first line is somebody else's (written by hand, edited in GMEDIT or
   shipped in the program's folder) and is never overwritten.
*/

#ifndef WEDOS_MODEL_GAME_METADATA_H
#define WEDOS_MODEL_GAME_METADATA_H

static const char GameMetadataFile[] = "METADATA.INI";
static const char GameMetadataMark[] = "; Written by WEDOS from INFO.INI";

class GameMetadata {
public:
  enum { Size = 1024 };

  /* Whether the METADATA.INI text is missing (NULL) or one WEDOS wrote. */
  static bool isReplaceable( const char *text );
  /* The METADATA.INI of the INFO.INI text into out (Size bytes), terminated: its length. */
  static unsigned fromInfo( const char *info, char *out );
};

#endif
