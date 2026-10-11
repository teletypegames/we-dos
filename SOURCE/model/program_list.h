/*
   The programs of the store and the installed ones, sorted by title. Each program has a
   block of its own: 200 of them do not fit in one 64 KB segment.
*/

#ifndef DOSINST_MODEL_PROGRAM_LIST_H
#define DOSINST_MODEL_PROGRAM_LIST_H

#include "program.h"

class ProgramList {
public:
  enum { Capacity = 200 };

  ProgramList();
  ~ProgramList();
  void clear();
  int count() const;
  bool isFull() const;
  Program &at( int i );
  /* A new, cleared program at the end; NULL when the list is full or memory is out. */
  Program *add();
  void dropLast();
  void removeAt( int i );
  Program *find( const char *dir );
  void sortByTitle();

private:
  ProgramList( const ProgramList & );
  ProgramList &operator=( const ProgramList & );

  Program *items_[Capacity];
  int count_;
};

#endif
