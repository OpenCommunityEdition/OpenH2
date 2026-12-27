/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_precomputed_lighting.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

void precomputed_lighting_initialize(void)
{
}

void precomputed_lighting_dispose(void)
{
}

void precomputed_lighting_initialize_for_new_map(void)
{
}

void precomputed_lighting_dispose_from_old_map(void)
{
}

void precomputed_lighting_initialize_for_new_structure_bsp(void)
{
#ifdef TAG_BUILD
	structure_bsp *structure = global_structure_bsp_get();

	tag_block_resize(&structure->precomputed_lighting, 0);
#endif
}

void precomputed_lighting_dispose_from_old_structure_bsp(void)
{
}
