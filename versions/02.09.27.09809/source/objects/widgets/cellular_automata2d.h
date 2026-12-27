#ifndef __CELLULAR_AUTOMATA2D_H__
#define __CELLULAR_AUTOMATA2D_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

long cellular_automata2d_new(long definition_index);
void cellular_automata2d_delete(void);
void cellular_automata2d_submit(long object_index, long widget_index);
void cellular_automata2d_update(real dt);

#endif // __CELLULAR_AUTOMATA2D_H__
