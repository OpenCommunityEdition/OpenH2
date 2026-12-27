/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_block_field_extractor.h"

#include "math/real_math.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "sapien/bit_vector.h"
#include "sapien/editor.h"
#include "sapien/item_transactions.h"
#include "sapien/tag_block_interface.h"
#include "sapien/type_list_interface.h"
#include "scenario/scenario.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_groups.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "scenario_block_field_extractor.cpp"

/* ---------- prototypes */

static void object_try_to_delete(long object_index);
bool can_edit_block_field(block_interface_wrapper<s_scenario_object> const &block, bit_vector const &selection, bool (*can_edit_element)(s_scenario_object const *scenario_object));
bool can_edit_scenario_object_type(s_scenario_object const *scenario_object);
bool can_edit_scenario_object_transform(s_scenario_object const *scenario_object);

/* ---------- code */

scenario_block_field_extractor::scenario_block_field_extractor(field_information_extractor *parent, long block_offset, block_constant_data const &block_data, long object_type, unsigned long group_tag) :
	block_field_extractor(parent, 6, block_offset, block_data),
	object_type(object_type),
	group_tag(group_tag)
{
}

void scenario_block_field_extractor::initialize_for_new_map()
{
	block_field_extractor::initialize_for_new_map();
	type_definition = object_type != NONE ? object_type_definition_get(object_type) : NULL;

	if (type_definition && type_definition->placement_tag_block_offset != NONE)
	{
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL);

		match_warn(THIS_FILE, 53, get_tag_block()->matches_real_block(scenario_datums));
	}

	object_indices.resize(get_tag_block()->count());
	std::fill(object_indices.begin(), object_indices.end(), NONE);
	reset();
}

void scenario_block_field_extractor::dispose_from_old_map()
{
	object_indices.resize(0);
}

void scenario_block_field_extractor::reset()
{
	long count = get_count();
	long old_count = object_indices.size();

	if (count > old_count)
	{
		object_indices.resize(count);
		std::fill(object_indices.begin() + old_count, object_indices.end(), NONE);
	}
	else if (count < old_count)
	{
		std::for_each(object_indices.begin() + count, object_indices.end(), object_try_to_delete);
		object_indices.resize(count);
	}

	for (long index = 0; index < count; ++index)
	{
		synchronize_object(index);
	}
}

void scenario_block_field_extractor::update(tag_field const *field, void const *source, void *destination, bit_vector const &selection)
{
	block_field_extractor::update(field, source, destination, selection);

	for (long index = selection.first_set_flag(); index != NONE; index = selection.next_set_flag(index))
	{
		synchronize_object(index);
	}
}

long scenario_block_field_extractor::add_item()
{
	long index = block_field_extractor::add_item();

	if (index != NONE)
	{
		((s_scenario_object *)get_element_address(index))->header.name_index = NONE;
		object_indices[dynamic_array_add_element(&object_indices)] = NONE;
		synchronize_object(index);
	}

	return index;
}

void scenario_block_field_extractor::delete_selection(delete_item_transaction const &transaction)
{
	for (long index = transaction.deleted_items.last_set_flag(); index != NONE; index = transaction.deleted_items.prev_set_flag(index))
	{
		if (object_indices[index] != NONE)
		{
			object_destroy(object_indices[index]);
		}

		dynamic_array_delete_element(&object_indices, index);
	}

	block_field_extractor::delete_selection(transaction);
	reset();
}

void scenario_block_field_extractor::set_selection(select_item_transaction const &transaction)
{
	block_field_extractor::set_selection(transaction);
}

void scenario_block_field_extractor::activate()
{
	block_field_extractor::activate();
	global_type_list->set_active_palette(group_tag != NONE ? group_tag : type_definition ? type_definition->group_tag : NONE);
}

void scenario_block_field_extractor::deactivate()
{
	global_type_list->set_active_palette(NONE);
	block_field_extractor::deactivate();
}

bool scenario_block_field_extractor::can_edit_field_data(tag_field const *field, void const *data, bit_vector const &selection)
{
	bool can_edit = true;
	block_interface_wrapper<s_scenario_object> object_block(get_tag_block());

	if (!editor_globals.expert_mode)
	{
		switch (field->id)
		{
		case 'type':
			can_edit = can_edit_block_field(object_block, selection, can_edit_scenario_object_type);
			break;

		case 'poin':
		case 'orie':
		case 'scal':
			can_edit = can_edit_block_field(object_block, selection, can_edit_scenario_object_transform);
			break;

		default:
			can_edit = block_field_extractor::can_edit_field_data(field, data, selection);
			break;
		}
	}

	return can_edit;
}

long scenario_block_field_extractor::index_from_object_index(long object_index)
{
	long index = std::find(object_indices.begin(), object_indices.end(), object_index) - object_indices.begin();

	return PIN(index, 0, object_indices.size() - 1) == index ? index : NONE;
}

void scenario_block_field_extractor::synchronize_object(long index)
{
	if (object_type != NONE)
	{
		object_indices[index] = object_placement_synchronize_in_editor(object_indices[index], object_type, index);
	}
}

scenario_block_field_extractor_factory::scenario_block_field_extractor_factory(long block_offset, long object_type, void (*initialize_element)(void *)) :
	block_field_extractor_factory(0, block_offset, initialize_element, NULL),
	object_type(object_type),
	group_tag(NONE)
{
}

scenario_block_field_extractor_factory::scenario_block_field_extractor_factory(long block_offset, long unused, unsigned long group_tag, void (*initialize_element)(void *)) :
	block_field_extractor_factory(0, block_offset, initialize_element, NULL),
	object_type(NONE),
	group_tag(group_tag)
{
}

block_field_extractor *scenario_block_field_extractor_factory::create(field_information_extractor *parent)
{
	block_field_extractor *field_extractor;

	if (!block_data.definition)
	{
		tag_field const *fields = parent->get_fields();
		tag_field_scan_state scan;

		tag_field_scan_state_new(&scan, fields, NULL);
		tag_field_scan_state_add_field_type(&scan, _field_block);

		while (tag_field_scan(&scan))
		{
			match_assert(THIS_FILE, 288, scan.field->type==_field_block);

			if (scan.offset - scan.size == block_offset)
			{
				block_data.definition = (tag_block_definition const *)scan.field->definition;
				break;
			}
		}

		match_assert(THIS_FILE, 297, block_data.definition);
	}

	if (editor_globals.no_render)
	{
		field_extractor = new block_field_extractor(parent, 6, block_offset, block_data);
	}
	else
	{
		field_extractor = new scenario_block_field_extractor(parent, block_offset, block_data, object_type, group_tag);
	}

	match_assert(THIS_FILE, 311, field_extractor);

	if (parent)
	{
		parent->add_child_info(field_extractor);
	}

	return field_extractor;
}

static void object_try_to_delete(long object_index)
{
	if (object_index != NONE && object_try_and_get(object_index))
	{
		object_delete_immediately(object_index);
	}
}

bool can_edit_block_field(block_interface_wrapper<s_scenario_object> const &block, bit_vector const &selection, bool (*can_edit_element)(s_scenario_object const *scenario_object))
{
	bool can_edit = true;

	for (long index = selection.first_set_flag(); can_edit && index != NONE; index = selection.next_set_flag(index))
	{
		can_edit = can_edit_element(block.get_element(index));
	}

	return can_edit;
}

bool can_edit_scenario_object_type(s_scenario_object const *scenario_object)
{
	return !TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_type_bit);
}

bool can_edit_scenario_object_transform(s_scenario_object const *scenario_object)
{
	return !TEST_FLAG(scenario_object->object.placement_flags, _scenario_object_placement_editor_lock_position_and_rotation_bit);
}
