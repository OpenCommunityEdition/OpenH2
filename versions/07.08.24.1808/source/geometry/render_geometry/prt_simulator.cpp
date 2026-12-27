/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_group_tags.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/render_geometry/prt_simulation.h"
#include "tool/tool.h"

#include <stdio.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\prt_simulator.cpp"

/* ---------- code */

/* the name is a guess: one of the commands of tool, no longer in its table */
void prt_simulator(wchar_t **arguments)
{
	wchar_t const *tag_name = arguments[0];

	simulate_render_model_prt(tag_name);
}

bool simulate_render_model_prt(wchar_t const *tag_name)
{
	long tag_index = NONE;
	char tag_name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, tag_name, -1, tag_name_char, sizeof(tag_name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 32, false);
	}

	tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (tag_index != NONE)
	{
		render_model_definition *render_model;
		bool success;

		csmemset(prt_lods, 0, sizeof(prt_lods));
		prt_lod_count = 0;
		prt_total_vertex_count = 0;
		prt_total_triangle_count = 0;

		render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);
		if (tool_can_save_tag(tag_index, false))
		{
			char gemoetry_data_file_name[260];
			char prt_data_file_name[260];
			long cluster_basis_size;
			long vertices_size;
			long file_size;

			success = collect_prt_lods(render_model);
			if (!success)
			{
				error(_error_silent, c_string_resource(3689).c_str(), c_string_converter(tag_name).get_wide());
				return false;
			}

			/* original bugs: %s is given a wide string */
			sprintf_s(gemoetry_data_file_name, sizeof(gemoetry_data_file_name), "C:\\halo2\\tags\\%s.msb", tag_name);
			sprintf_s(prt_data_file_name, sizeof(prt_data_file_name), "C:\\halo2\\tags\\%s.prt", tag_name);

			success = write_prt_mesh_file(gemoetry_data_file_name, render_model);
			if (!success)
			{
				error(_error_silent, c_string_resource(3690).c_str());
				return false;
			}

			success = run_prt_simulator(gemoetry_data_file_name);
			if (!success)
			{
				error(_error_silent, c_string_resource(3691).c_str());
				return false;
			}

			cluster_basis_size = prt_lod_count * PRT_CLUSTER_BASIS_SIZE;
			vertices_size = prt_total_vertex_count * PRT_VERTEX_SIZE;
			file_size = cluster_basis_size + vertices_size;

			success = import_prt_file(prt_data_file_name, file_size, render_model);
			if (!success)
			{
				error(_error_silent, c_string_resource(3691).c_str());
				return false;
			}

			tag_save(tag_index);
		}
		else
		{
			error(_error_silent, c_string_resource(3426).c_str(), c_string_converter(tag_name).get_wide());
		}
		tag_unload(tag_index);
	}

	return true;
}
