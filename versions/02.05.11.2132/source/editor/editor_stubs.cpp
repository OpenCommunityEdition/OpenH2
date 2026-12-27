/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_stubs.h"
#include "math/color_math.h"

/* ---------- public code */

void editor_render(void)
{
}

bool game_in_editor(void)
{
	return false;
}

bool editor_should_render_object(long object_index)
{
	return true;
}

void editor_initialize(void)
{
}

void editor_dispose(void)
{
}

void editor_initialize_for_new_map(void)
{
}

void editor_dispose_from_old_map(void)
{
}

void editor_initialize_for_new_structure_bsp(void)
{
}

void editor_dispose_from_old_structure_bsp(void)
{
}

void editor_update(void)
{
}

bool editor_should_resolve_block_references(tag_field const *block_field)
{
	return true;
}

bool editor_should_resolve_tag_reference(tag_field const *reference_field)
{
	return true;
}

void editor_save_progress(void)
{
}

void editor_get_cluster_color(structure_cluster const *cluster, real_rgb_color *color)
{
	*color = *global_real_rgb_grey;
}
