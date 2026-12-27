/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_scenario_definitions.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\editor\\editor_scenario_definitions.cpp"

/* ---------- prototypes */

static bool translate_folder_index_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_data, tag_field const *new_fields, long new_count, long new_element_size, void *new_data);

/* ---------- tag definitions */

GLOBAL_TAG_BLOCK(g_scenario_editor_folder_block, k_maximum_scenario_editor_folders, sizeof(s_scenario_editor_folder), NULL, NULL, NULL)
{
	{ _field_long_block_index, "parent folder", &g_scenario_editor_folder_block },
	{ _field_long_string, "name^" },
	FIELD_TERMINATOR
};

static tag_field folder_index_fields_v1[] =
{
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field folder_index_fields_v2[] =
{
	{ _field_short_block_index, "", &g_scenario_editor_folder_block, 'ugly' },
	FIELD_TERMINATOR
};

static tag_field_set g_scenario_editor_folder_index_overlay_struct_block_field_sets[] =
{
	TAG_FIELD_SET(folder_index_fields_v1, 0, translate_folder_index_v1_v2, sizeof(short)),
	TAG_FIELD_SET(folder_index_fields_v2, 0, NULL, sizeof(short))
};

static TAG_BLOCK_WITH_FIELD_SETS(g_scenario_editor_folder_index_overlay_struct_block, "g_scenario_editor_folder_index_overlay_struct", 1, g_scenario_editor_folder_index_overlay_struct_block_field_sets, NULL, NULL, NULL, NULL);

tag_struct_definition g_scenario_editor_folder_index_overlay_struct = { "g_scenario_editor_folder_index_overlay_struct", 'fold', "", &g_scenario_editor_folder_index_overlay_struct_block };

/* ---------- code */

/* version 1 had only padding here */
static bool translate_folder_index_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_data, tag_field const *new_fields, long new_count, long new_element_size, void *new_data)
{
	match_assert(THIS_FILE, 42, version==0);
	match_assert(THIS_FILE, 43, old_count==1);
	match_assert(THIS_FILE, 44, new_count==1);
	match_assert(THIS_FILE, 45, old_fields==folder_index_fields_v1);
	match_assert(THIS_FILE, 46, new_fields==folder_index_fields_v2);
	match_assert(THIS_FILE, 47, old_element_size==sizeof(short));
	match_assert(THIS_FILE, 48, new_element_size==sizeof(short));
	match_assert(THIS_FILE, 49, old_data);
	match_assert(THIS_FILE, 50, new_data);

	*(short *)new_data = NONE;

	return true;
}

#endif // TAG_BUILD
