#ifndef __GARBAGE_DEFINITIONS_H__
#define __GARBAGE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "items/item_definitions.h"

/* ---------- types */

struct _garbage_definition
{
	long unused[42];
};

struct garbage_definition
{
	_object_definition object;
	_item_definition item;
	_garbage_definition garbage;
};

/* ---------- globals */

extern tag_reference_definition global_garbage_reference;

#endif // __GARBAGE_DEFINITIONS_H__
