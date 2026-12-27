/* ---------- headers */

#include "stdafx.h"

#include "memory/crc.h"
#include "render/old_render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_names.h"
#include "sapien/editor_names_definitions.h"
#include "sapien/editor_scenario_palette.h"
#include "sapien/utility_wrappers.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#include "math/real_math.h"

#include <algorithm>
#include <map>

/* ---------- types */

/* The indices of the names with each checksum. */
typedef std::map<unsigned long, dynamic_array_wrapper<short> > name_map;

/* ---------- prototypes */

bool validate_names_for_block(WTL::CString &errors, tag_block *block, editor_name_checker *checker, char const *parent_name);

/* ---------- globals */

name_map crc_name_map;
WTL::CString errors;

/* ---------- code */

static inline void delete_name(tag_block *block, long name_index)
{
	scenario *scenario = global_scenario_get();

	editor_delete_palette_entry(block, name_index, global_scenario_index);
}

void editor_names_initialize_for_new_map(void)
{
	editor_names_preprocess_before_save();
}

void editor_names_dispose_from_old_map(void)
{
	crc_name_map.clear();
}

/* Makes all names lower case, deletes those that are empty or not used, and sorts the others into the map. */
void editor_names_preprocess_before_save(void)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);
	short i;

	for (i = 0; i < name_block.size(); i++)
	{
		long name_index = name_block.size() - i - 1;

		if (!strlen(name_block[name_index].name))
		{
			delete_name(name_block.block, name_index);
		}
		else
		{
			_strlwr(name_block[name_index].name);
		}
	}

	{
		tag_field *fields = tag_group_get(SCENARIO_GROUP_TAG)->header_block_definition->current_field_set->field_ptr;
		recursive_field_iterator object_block_iterator(fields, global_scenario_get());
		bit_vector used_names;

		used_names.resize(name_block.size());
		used_names.clear();
		object_block_iterator.add_scan_type(_field_short_block_index);
		object_block_iterator.add_scan_type(_field_long_block_index);

		while (object_block_iterator.next())
		{
			tag_field_scan_state *parent = object_block_iterator.get_parent();
			tag_block *block = name_block.block;

			if (object_block_iterator.get().field->definition == block->definition && parent)
			{
				long name_index = tag_field_get_block_index(object_block_iterator.get().field, object_block_iterator.get().address, false);

				if (name_index != NONE)
				{
					used_names.set_flag(name_index, true);
				}
			}
		}

		for (i = 0; i < name_block.size(); i++)
		{
			long name_index = name_block.size() - i - 1;

			if (!used_names[name_index])
			{
				delete_name(name_block.block, name_index);
			}
		}
	}

	crc_name_map.clear();

	for (i = 0; i < name_block.size(); i++)
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[i].name, strlen(name_block[i].name));
		crc_name_map[crc].push_back(i);
	}
}

void editor_names_update_name(short name_index, char const *name)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);

	if (strlen(name_block[name_index].name))
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[name_index].name, strlen(name_block[name_index].name));

		if (crc_name_map.find(crc) != crc_name_map.end())
		{
			dynamic_array_wrapper<short> &indices = crc_name_map[crc];
			short index = std::find(indices.begin(), indices.end(), name_index) - indices.begin();

			if (index < indices.size())
			{
				dynamic_array_delete_element(&indices, index);
			}
		}
	}

	strncpy(name_block[name_index].name, name, sizeof(name_block[name_index].name) - 1);

	if (strlen(name_block[name_index].name))
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[name_index].name, strlen(name_block[name_index].name));
		crc_name_map[crc].push_back(name_index);
	}
}

short editor_names_get_count(char const *name)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);
	short count = 0;
	unsigned long crc;

	crc_new(&crc);
	crc_checksum_buffer(&crc, name, strlen(name));

	if (crc_name_map.find(crc) != crc_name_map.end())
	{
		dynamic_array_wrapper<short> &indices = crc_name_map[crc];

		for (long i = 0; i < indices.size(); i++)
		{
			if (!csstricmp(name_block[indices[i]].name, name))
			{
				count++;
			}
		}
	}

	return count;
}

void editor_names_render(void)
{
	if (!errors.IsEmpty())
	{
		OLD_render_debug_string(errors);
	}
}

static inline char const *get_name(tag_block *block, editor_name_checker *checker, short const &index)
{
	long offset = checker->name_offset;
	char const *element = (char const *)tag_block_get_element(block, index);

	return element + offset;
}

bool validate_names_for_block(WTL::CString &errors, tag_block *block, editor_name_checker *checker, char const *parent_name)
{
	bool valid = true;
	name_map block_name_map;

	for (long i = 0; i < block->count; i++)
	{
		char const *element = (char const *)tag_block_get_element(block, i);
		char const *name = element + checker->name_offset;

		if (strlen(name))
		{
			unsigned long crc;

			crc_new(&crc);
			crc_checksum_buffer(&crc, name, strlen(name));
			block_name_map[crc].push_back(i);
		}
	}

	for (name_map::const_iterator iter = block_name_map.begin(); iter != block_name_map.end(); ++iter)
	{
		dynamic_array_wrapper<short> const &indices = iter->second;

		for (long j = 0; j < indices.size(); j++)
		{
			for (long k = j + 1; k < indices.size(); k++)
			{
				char const *first_name = get_name(block, checker, indices[j]);
				char const *second_name = get_name(block, checker, indices[k]);

				if (!csstricmp(first_name, second_name))
				{
					if (!checker->shared_name_prefix || strstr(first_name, checker->shared_name_prefix) != first_name)
					{
						checker->print_name_error(checker, block, errors, indices[j], indices[k], parent_name);
						valid = false;
					}
				}
			}
		}
	}

	return valid;
}

bool validate_names(void)
{
	bool valid = true;

	errors = "Compiling errors:|n";
	editor_names_preprocess_before_save();

	for (editor_name_checker *checker = name_checkers; checker->block_offset != NONE; checker++)
	{
		tag_block *block = (tag_block *)((char *)global_scenario_get() + checker->block_offset);

		valid = validate_names_for_block(errors, block, checker, NULL) && valid;
	}

	if (valid)
	{
		errors.Empty();
	}

	return valid;
}
