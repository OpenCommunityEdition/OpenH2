/* ---------- headers */

#include "stdafx.h"
#include "ide_frame.h"

#include "interface/terminal.h"
#include "math/real_math.h"
#include "sapien/editor.h"
#include "scenario/scenario.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "ide_calculate_baggage.cpp"

/* ---------- globals */

static std::map<const char *, std::map<std::pair<tag_field *, tag_field *>, long> > field_sizes;
static std::vector<const char *> visited_tags;
static std::map<CString, long> bloat_sizes;
static std::map<CString, long> block_sizes;

/* ---------- code */

long calculate_baggage_recursive(const char *group_name, const char *block_name, long element_count, tag_field *fields, void *address)
{
	long total = 0;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, address);
	tag_field_scan_state_add_field_type(&state, _field_tag_reference);
	tag_field_scan_state_add_field_type(&state, _field_block);
	tag_field_scan_state_add_field_type(&state, _field_data);
	tag_field_scan_state_add_field_type(&state, _field_pad);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
		case _field_tag_reference:
		{
			tag_reference *reference = (tag_reference *)state.address;

			if (reference && reference->index != NONE)
			{
				unsigned long index;

				for (index = 0; index < visited_tags.size(); index++)
				{
					if (strcmp(reference->name, visited_tags[index]) == 0)
					{
						break;
					}
				}

				if (index >= visited_tags.size())
				{
					resolve_tag_reference(reference);
					visited_tags.push_back(reference->name);

					tag_group *group = tag_group_get(reference->group_tag);
					void *tag = tag_get(reference->group_tag, reference->index);

					total += calculate_baggage_recursive(tag_group_get(reference->group_tag)->name, "", 1, group->header_block_definition->current_field_set->field_ptr, tag);
				}
			}
			break;
		}

		case _field_block:
		{
			tag_block *block = (tag_block *)state.address;

			if (block && block->count)
			{
				total += calculate_baggage_recursive(group_name, block->definition->name, block->count, block->definition->current_field_set->field_ptr, block->address);

				CString name;

				name.Format("%s::%s", group_name, block->definition->name);
				block_sizes[name] += tag_block_size(block);
			}
			break;
		}

		case _field_data:
		{
			tag_data *data = (tag_data *)state.address;
			CString name;

			name.Format("%s::%s", group_name, data->definition->name);
			block_sizes[name] += data->size;
			break;
		}

		case _field_pad:
		{
			CString name;

			name.Format("%s::%s", group_name, block_name);
			bloat_sizes[name] += state.size * element_count;
			total += state.size * element_count;
			break;
		}

		default:
			match_unreachable(THIS_FILE, 120);
		}
	}

	return total;
}

LRESULT CMainFrame::OnCalculateBaggage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	visited_tags.clear();

	tag_group *group = tag_group_get(SCENARIO_GROUP_TAG);
	long total = calculate_baggage_recursive(group->name, "", 1, tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr, global_scenario_get());
	CString bloat;
	CString sizes;
	std::map<CString, long>::const_iterator iterator;

	bloat.Format("aggregate bloat: %d\n", total);

	for (iterator = bloat_sizes.begin(); iterator != bloat_sizes.end(); ++iterator)
	{
		CString new_str;

		new_str.Format("%s\tbloat:\t%d\n", iterator->first, iterator->second);
		bloat += new_str;
	}

	for (iterator = block_sizes.begin(); iterator != block_sizes.end(); ++iterator)
	{
		CString new_str;

		new_str.Format("%s\ttotal size:\t%d\n", iterator->first, iterator->second);
		sizes += new_str;
	}

	FILE *output = fopen("baggage.txt", "a+t");

	fprintf(output, "==scenario file %s==\n", editor_globals.options.map_name);
	fprintf(output, "%s\n\n", (LPCTSTR)bloat);
	fprintf(output, "==block sizes==\n\n");
	fprintf(output, "%s\n", (LPCTSTR)sizes);
	fclose(output);

	terminal_printf(global_real_argb_white, "Bloat dumped to baggage.txt");

	return 0;
}
