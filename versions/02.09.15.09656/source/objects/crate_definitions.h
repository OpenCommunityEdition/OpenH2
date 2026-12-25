#ifndef __CRATE_DEFINITIONS_H__
#define __CRATE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"

/* ---------- constants */

enum
{
	_crate_definition_does_not_block_aoe_bit = 0,
	k_number_of_crate_definition_flags
};

/* ---------- macros */

#define CRATE_DEFINITION_TAG 'bloc'

/* ---------- types */

struct _crate_definition
{
	word flags;
	word pad;
};

struct crate_definition
{
	_object_definition object;
	_crate_definition crate;
};

#endif // __CRATE_DEFINITIONS_H__
