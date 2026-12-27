/* ---------- headers */

#include "stdafx.h"

#include "memory/crc.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_names.h"
#include "sapien/editor_names_definitions.h"
#include "sapien/utility_wrappers.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "toolbox/array_helpers.h"
#include "toolbox/tag_helpers.h"
#include "math/real_math.h"

#include <algorithm>
#include <map>

/* ---------- constants */

#define THIS_FILE ".\\editor_names.cpp"

enum
{
	k_editor_names_errors_length = 1024
};

/* ---------- types */

/* The indices of the names with each checksum. */
typedef std::map<unsigned long, dynamic_array_wrapper<long> > name_map;

/* ---------- prototypes */

bool validate_names_for_block(CString &errors, tag_block *block, editor_name_checker *checker, char const *parent_name);

/* ---------- globals */

name_map crc_name_map;
char editor_names_errors[k_editor_names_errors_length];

/* ---------- code */

/* Goes through the blocks of the scenario whose elements refer to the names. */
class object_name_block_iterator
{
public:
	object_name_block_iterator() :
		object_type(0)
	{
	}

	tag_block *next()
	{
		tag_block *block = NULL;

		while (!block && object_type < NUMBER_OF_OBJECT_TYPES)
		{
			if (object_type_definition_get((e_object_type)object_type)->placement_tag_block_offset != NONE)
			{
				block = scenario_get_object_type_scenario_datums(global_scenario_get(), (e_object_type)object_type, NULL);
			}

			object_type++;
		}

		if (!block && object_type == NUMBER_OF_OBJECT_TYPES)
		{
			block = &global_scenario_get()->lights;
			object_type++;
		}

		return block;
	}

private:
	long object_type;
};

/* Makes all names lower case and sorts them into the map. */
static void editor_names_rebuild_map(void)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);

	for (long i = 0; i < name_block.size(); i++)
	{
		csstrnlwr(name_block[i].name, sizeof(name_block[i].name));
	}

	crc_name_map.clear();

	for (long index = 0; index < name_block.size(); index++)
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[index].name, strlen(name_block[index].name));
		crc_name_map[crc].push_back(index);
	}
}

void editor_names_initialize_for_new_map(void)
{
	editor_names_rebuild_map();
	csstrnzcpy(editor_names_errors, "", sizeof(editor_names_errors));
}

void editor_names_dispose_from_old_map(void)
{
	crc_name_map.clear();
}

/* Deletes the names that are empty or not used. */
void editor_names_preprocess_before_save(void)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);

	for (long i = 0; i < name_block.size(); i++)
	{
		csstrnlwr(name_block[i].name, sizeof(name_block[i].name));
	}

	{
		long name_indices[MAXIMUM_OBJECT_NAMES_PER_SCENARIO];
		bit_vector invalid_names;

		long name_count = name_block.block->count;

		invalid_names.resize(name_count);
		invalid_names.set();

		object_name_block_iterator object_block_iterator;

		for (tag_block *block = object_block_iterator.next(); block; block = object_block_iterator.next())
		{
			for (long i = 0; i < block->count; i++)
			{
				s_scenario_object_header const *header = (s_scenario_object_header const *)tag_block_get_element(block, i);
				long name_index = header->name_index;

				if (name_index != NONE && name_block[name_index].name[0])
				{
					invalid_names.set_flag(name_index, false);
				}
			}
		}

		tag_block_delete_elements_and_adjust_indexes(global_scenario_index, name_block.block, invalid_names.get_bits_direct());
		build_old_to_new_index_map(invalid_names.get_bits_direct(), name_indices, invalid_names.size());
		object_placement_reindex_object_names(name_indices, invalid_names.size());
	}

	editor_names_rebuild_map();
	editor_reregister_objects();
}

void editor_names_update_name(long name_index, char const *name)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);

	if (strlen(name_block[name_index].name))
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[name_index].name, strlen(name_block[name_index].name));

		if (crc_name_map.find(crc) != crc_name_map.end())
		{
			dynamic_array_wrapper<long> &indices = crc_name_map[crc];
			long index = std::find(indices.begin(), indices.end(), name_index) - indices.begin();

			if (index < indices.size())
			{
				dynamic_array_delete_element(&indices, index);
			}
		}
	}

	csstrnzcpy(name_block[name_index].name, name, sizeof(name_block[name_index].name));

	if (strlen(name_block[name_index].name))
	{
		unsigned long crc;

		crc_new(&crc);
		crc_checksum_buffer(&crc, name_block[name_index].name, strlen(name_block[name_index].name));
		crc_name_map[crc].push_back(name_index);
	}
}

long editor_names_get_count(char const *name)
{
	tag_block_wrapper<scenario_object_name> name_block(&global_scenario_get()->object_names);
	long count = 0;
	unsigned long crc;

	crc_new(&crc);
	crc_checksum_buffer(&crc, name, strlen(name));

	if (crc_name_map.find(crc) != crc_name_map.end())
	{
		dynamic_array_wrapper<long> &indices = crc_name_map[crc];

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
}

static inline char const *get_name(tag_block *block, editor_name_checker *checker, long const &index)
{
	long offset = checker->name_offset;
	char const *element = (char const *)tag_block_get_element(block, index);

	return element + offset;
}

bool validate_names_for_block(CString &errors, tag_block *block, editor_name_checker *checker, char const *parent_name)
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
		dynamic_array_wrapper<long> const &indices = iter->second;

		for (long j = 0; j < indices.size(); j++)
		{
			for (long k = j + 1; k < indices.size(); k++)
			{
				bool conflict;

				if (checker->names_conflict)
				{
					conflict = checker->names_conflict(checker, block, indices[j], indices[k]);
				}
				else
				{
					char const *first_name = get_name(block, checker, indices[j]);

					char const *second_name = get_name(block, checker, indices[k]);

					conflict = csstricmp(first_name, second_name) == 0 &&
						!(checker->shared_name_prefix && strstr(first_name, checker->shared_name_prefix) == first_name);
				}

				if (conflict)
				{
					checker->print_name_error(checker, block, errors, indices[j], indices[k], parent_name);
					valid = false;
				}
			}
		}
	}

	return valid;
}

static bool validate_name_collection(CString &errors, c_editor_name_checker *collection)
{
	bool valid = true;
	name_map block_name_map;
	long count = collection->get_count();

	for (long i = 0; i < count; i++)
	{
		char name_buffer[256];

		collection->get_name(i, name_buffer, sizeof(name_buffer));

		if (strlen(name_buffer))
		{
			unsigned long crc;

			csstrnlwr(name_buffer, sizeof(name_buffer));
			crc_new(&crc);
			crc_checksum_buffer(&crc, name_buffer, strlen(name_buffer));
			block_name_map[crc].push_back(i);
		}
	}

	for (name_map::const_iterator iter = block_name_map.begin(); iter != block_name_map.end(); ++iter)
	{
		dynamic_array_wrapper<long> const &indices = iter->second;

		for (long j = 0; j < indices.size(); j++)
		{
			for (long k = j + 1; k < indices.size(); k++)
			{
				if (collection->names_conflict(indices[j], indices[k]))
				{
					errors += collection->get_error(indices[j], indices[k]) + "\r\n";
					valid = false;
				}
			}
		}
	}

	return valid;
}

bool validate_names(CString *out_error_string)
{
	match_assert(THIS_FILE, 343, out_error_string);

	bool valid = true;

	*out_error_string = "Compiling errors:\r\n";
	editor_names_preprocess_before_save();

	editor_name_checker *checker = name_checkers;

	while (checker->block_offset != NONE)
	{
		tag_block *block = (tag_block *)((char *)global_scenario_get() + checker->block_offset);

		valid = validate_names_for_block(*out_error_string, block, checker, NULL) && valid;
		checker++;
	}

	for (editor_name_collection_new_proc *collection_new = name_collections; *collection_new; collection_new++)
	{
		c_editor_name_checker *collection = (*collection_new)(global_scenario_index);

		valid = validate_name_collection(*out_error_string, collection) && valid;
		delete collection;
	}

	if (valid)
	{
		out_error_string->Empty();
	}

	return valid;
}

