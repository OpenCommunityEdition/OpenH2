/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "game/players.h"
#include "objects/object_deleted_procs.h"
#include "objects/objects.h"

/* ---------- globals */

object_deleted_proc object_deleted_procs[] =
{
	objects_fix_for_deleted_object,
	ai_handle_deleted_object,
	players_handle_deleted_object
};

/* ---------- public code */

void object_deleted_procs_call(long deleted_object_index)
{
	for (short proc_index = 0; proc_index < NUMBEROF(object_deleted_procs); proc_index++)
	{
		object_deleted_procs[proc_index](deleted_object_index);
	}
}
