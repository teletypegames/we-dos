/*
   FILES.LST of a program on the server: "crc32 size path" per line (hex CRC-32, decimal
   size, the path inside the program's folder).
*/

#ifndef DOSINST_MODEL_MANIFEST_H
#define DOSINST_MODEL_MANIFEST_H

#include <stdint.h>

static const char ManifestFile[] = "FILES.LST";

class Manifest {
public:
  enum { Size = 16384u };

  /* text: the file, or NULL when the program has none */
  explicit Manifest( const char *text );
  bool isPresent() const;
  bool find( const char *path, uint32_t &crc, uint32_t &size ) const;

private:
  const char *text_;
};

#endif
