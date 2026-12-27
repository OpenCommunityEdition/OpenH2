/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai.h"
#endif
#include "effects/effects.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "interface/first_person_weapons.h"
#include "objects/lights.h"
#include "objects/object_deleted_procs.h"
#include "objects/objects.h"

/* ---------- globals */

object_deleted_proc object_deleted_procs[] =
{
	objects_handle_deleted_object,
	lights_handle_deleted_object,
#ifndef TAG_BUILD
	ai_handle_deleted_object,
#endif
	players_handle_deleted_object,
	first_person_weapons_handle_deleted_object,
	game_engine_handle_deleted_object,
	hs_handle_deleted_object,
	effects_handle_deleted_object
};

/* ---------- public code */

/* The tools have no first person weapons: this empty function stands here in place of the one in interface/first_person_weapons.cpp. */
#ifdef TAG_BUILD
void first_person_weapons_handle_deleted_object(long object_index)
{
}
#endif

void object_deleted_procs_call(long deleted_object_index)
{
	for (long proc_index = 0; proc_index < NUMBEROF(object_deleted_procs); proc_index++)
	{
		object_deleted_procs[proc_index](deleted_object_index);
	}
}
