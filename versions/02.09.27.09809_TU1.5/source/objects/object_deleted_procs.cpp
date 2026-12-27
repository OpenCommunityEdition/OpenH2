/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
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
	ai_handle_deleted_object,
	players_handle_deleted_object,
	first_person_weapons_handle_deleted_object,
	game_engine_handle_deleted_object,
	hs_handle_deleted_object,
	effects_handle_deleted_object
};

/* ---------- public code */

void object_deleted_procs_call(long deleted_object_index)
{
	for (long proc_index = 0; proc_index < NUMBEROF(object_deleted_procs); proc_index++)
	{
		object_deleted_procs[proc_index](deleted_object_index);
	}
}
