/* ---------- headers */

#include "stdafx.h"
#include "sapien/ide_frame.h"
#include "sapien/editor.h"
#include "interface/terminal.h"
#include "math/color_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\ide_calculate_baggage.cpp"

/* ---------- globals */

static std::vector<char const *> visited_tags;
static std::map<CString, long> bloat_sizes;
static std::map<CString, long> total_sizes;
static std::map<char const *, std::map<std::pair<tag_field *, tag_field *>, long> > field_sizes;

/* ---------- code */

/* returns the bytes that are padding */
static long calculate_baggage(char const *name, char const *field_name, long count, tag_field const *fields, void const *address)
{
	long baggage = 0;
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
				unsigned int index;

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

					baggage += calculate_baggage(tag_group_get(reference->group_tag)->name, "", 1, group->header_block_definition->current_field_set->field_ptr, tag);
				}
			}
			break;
		}

		case _field_block:
		{
			tag_block *block = (tag_block *)state.address;

			if (block && block->count)
			{

				baggage += calculate_baggage(name, block->definition->name, block->count, block->definition->current_field_set->field_ptr, tag_block_get_element(block, 0));

				CString key;

				key.Format("%s::%s", name, block->definition->name);
				total_sizes[key] += tag_block_size(block);
			}
			break;
		}

		case _field_data:
		{
			tag_data *data = (tag_data *)state.address;
			CString key;

			key.Format("%s::%s", name, data->definition->name);
			total_sizes[key] += data->size;
			break;
		}

		case _field_pad:
		{
			CString key;

			key.Format("%s::%s", name, field_name);
			bloat_sizes[key] += count * state.size;
			baggage += count * state.size;
			break;
		}

		default:
			match_vassert(THIS_FILE, 121, FALSE, "unreachable");
		}
	}

	return baggage;
}

LRESULT CMainFrame::OnCalculateBaggage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	std::map<CString, long>::iterator iter;
	FILE *output;
	long baggage;

	visited_tags.clear();
	baggage = calculate_baggage(tag_group_get('scnr')->name, "", 1, tag_group_get('scnr')->header_block_definition->current_field_set->field_ptr, global_scenario_get());

	CString str;
	CString block_str;

	str.Format("aggregate bloat: %d\n", baggage);

	for (iter = bloat_sizes.begin(); iter != bloat_sizes.end(); ++iter)
	{
		CString new_str;

		new_str.Format("%s\tbloat:\t%d\n", iter->first, iter->second);
		str += new_str;
	}

	for (iter = total_sizes.begin(); iter != total_sizes.end(); ++iter)
	{
		CString new_str;

		new_str.Format("%s\ttotal size:\t%d\n", iter->first, iter->second);
		block_str += new_str;
	}

	output = fopen("baggage.txt", "a+t");
	fprintf(output, "==scenario file %s==\n", editor_globals.options.scenario_path);
	fprintf(output, "%s\n\n", str);
	fprintf(output, "==block sizes==\n\n");
	fprintf(output, "%s\n", block_str);
	fclose(output);
	terminal_printf(global_real_argb_white, "Bloat dumped to baggage.txt");

	return 0;
}
