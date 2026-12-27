#ifndef __ACTOR_TYPE_DEFINITIONS_H__
#define __ACTOR_TYPE_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_types.h"

/* ---------- constants */

#define ACTOR_TYPE_DEFINITIONS_H "..\\..\\source\\ai\\actor_type_definitions.h"

/* ---------- globals */

extern actor_type_definition actor_type_elite;
extern actor_type_definition actor_type_jackal;
extern actor_type_definition actor_type_grunt;
extern actor_type_definition actor_type_hunter;
extern actor_type_definition actor_type_engineer;
extern actor_type_definition actor_type_marine;
extern actor_type_definition actor_type_crew;
extern actor_type_definition actor_type_flood;
extern actor_type_definition actor_type_infection;
extern actor_type_definition actor_type_carrier;
extern actor_type_definition actor_type_sentinel;
extern actor_type_definition actor_type_mounted_weapon;

static actor_type_definition *actor_type_definitions[NUMBER_OF_ACTOR_TYPES] =
{
	&actor_type_elite,
	&actor_type_jackal,
	&actor_type_grunt,
	&actor_type_hunter,
	&actor_type_engineer,
	&actor_type_elite,
	&actor_type_marine,
	&actor_type_marine,
	&actor_type_crew,
	&actor_type_flood,
	&actor_type_infection,
	&actor_type_carrier,
	&actor_type_sentinel,
	&actor_type_sentinel,
	&actor_type_grunt,
	&actor_type_mounted_weapon
};

/* ---------- code */

static actor_type_definition *actor_type_definition_get(short actor_type)
{
	match_assert(ACTOR_TYPE_DEFINITIONS_H, 48, actor_type>=0 && actor_type<NUMBER_OF_ACTOR_TYPES);
	match_assert(ACTOR_TYPE_DEFINITIONS_H, 49, actor_type_definitions[actor_type]);
	match_assert(ACTOR_TYPE_DEFINITIONS_H, 52, actor_type_definitions[actor_type]->name);

	return actor_type_definitions[actor_type];
}

#endif // __ACTOR_TYPE_DEFINITIONS_H__
