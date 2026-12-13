#include <stdlib.h>

#include "program_list.h"
#include "../lib/doslib/core/str.h"

ProgramList::ProgramList() : count_( 0 ) {
  for ( int i = 0; i < Capacity; i++ ) items_[i] = NULL;
}

ProgramList::~ProgramList() {
  for ( int i = 0; i < Capacity; i++ ) free( items_[i] );
}

void ProgramList::clear() {
  count_ = 0;
}

int ProgramList::count() const {
  return count_;
}

bool ProgramList::isFull() const {
  return count_ >= Capacity;
}

Program &ProgramList::at( int i ) {
  return *items_[i];
}

Program *ProgramList::add() {
  if ( isFull() ) return NULL;
  if ( items_[count_] == NULL ) items_[count_] = (Program *)malloc( sizeof( Program ) );
  if ( items_[count_] == NULL ) return NULL;
  Program *p = items_[count_++];
  p->clear();
  return p;
}

void ProgramList::dropLast() {
  if ( count_ ) count_--;
}

void ProgramList::removeAt( int i ) {
  Program *removed = items_[i];
  for ( ; i < count_ - 1; i++ ) items_[i] = items_[i + 1];
  items_[count_ - 1] = removed;
  count_--;
}

Program *ProgramList::find( const char *dir ) {
  for ( int i = 0; i < count_; i++ ) {
    if ( cmpi( items_[i]->dir, dir ) == 0 ) return items_[i];
  }
  return NULL;
}

static int compareTitles( const void *a, const void *b ) {
  const Program *x = *(const Program *const *)a;
  const Program *y = *(const Program *const *)b;
  return cmpi( x->title(), y->title() );
}

void ProgramList::sortByTitle() {
  qsort( items_, count_, sizeof( items_[0] ), compareTitles );
}
