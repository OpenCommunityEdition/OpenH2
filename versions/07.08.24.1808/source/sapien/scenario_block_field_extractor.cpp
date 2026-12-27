/* ---------- headers */

#include "stdafx.h"
#include "sapien/scenario_block_field_extractor.h"

#include "editor/editor_stubs.h"
#include "math/real_math.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "sapien/bit_vector.h"
#include "sapien/editor.h"
#include "sapien/item_transactions.h"
#include "sapien/tag_block_interface.h"
#include "sapien/type_list_interface.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\scenario_block_field_extractor.cpp"

/* ---------- prototypes */

/* in scenario_definitions.cpp; its header lacks it */
long scenario_new_object_identifier(long tag_index, e_object_type object_type);
/* in editor.cpp */
bool editor_structure_bsp_is_active(void);

bool can_edit_block_field(block_interface_wrapper<s_scenario_object> const &block, bit_vector const &selection, bool (*can_edit_element)(s_scenario_object const *scenario_object));
bool can_edit_scenario_object_type(s_scenario_object const *scenario_object);
bool can_edit_scenario_object_transform(s_scenario_object const *scenario_object);
bool can_edit_scenario_object_name(s_scenario_object const *scenario_object);

/* ---------- globals */

/* an option of COptionsDlg */
extern bool editor_include_not_automatically_placed_objects;

static array_template<long> *g_editor_object_indices[k_object_types_count];

/* ---------- code */

e_object_type object_type_from_block_interface(tag_block_interface *block_interface)
{
	e_object_type object_type = (e_object_type)NONE;

	if (block_interface)
	{
		for (object_type = _object_type_biped; object_type < k_object_types_count; ++object_type)
		{
			object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE &&
				block_interface->matches_real_block(scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL)))
			{
				break;
			}
		}

		if (object_type == k_object_types_count)
		{
			object_type = (e_object_type)NONE;
		}
	}

	return object_type;
}

e_object_type object_type_from_block(tag_block const *block)
{
	e_object_type object_type = (e_object_type)NONE;

	if (block)
	{
		for (object_type = _object_type_biped; object_type < k_object_types_count; ++object_type)
		{
			object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE &&
				block == scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, NULL))
			{
				break;
			}
		}

		if (object_type == k_object_types_count)
		{
			object_type = (e_object_type)NONE;
		}
	}

	return object_type;
}

void scenario_block_field_extractor::set_selection(select_item_transaction const &transaction)
{
	block_field_extractor::set_selection(transaction);
}

void scenario_block_field_extractor::activate()
{
	block_field_extractor::activate();
	global_type_list->set_active_palette(group_tag != NONE ? group_tag : type_definition ? type_definition->group_tag : NONE);
	synchronize_objects();
}

void scenario_block_field_extractor::deactivate()
{
	global_type_list->set_active_palette(NONE);
	block_field_extractor::deactivate();
}

bool scenario_block_field_extractor::has_object_type() const
{
	return IN_RANGE(m_object_type, 0, k_object_types_count - 1);
}

scenario_block_field_extractor_factory::scenario_block_field_extractor_factory(long block_offset, e_object_type object_type, block_element_initialize_function initialize_element) :
	block_field_extractor_factory(0, block_offset, initialize_element, NULL),
	m_object_type(object_type),
	group_tag(NONE)
{
}

scenario_block_field_extractor_factory::scenario_block_field_extractor_factory(long block_offset, long unused, unsigned long group_tag, block_element_initialize_function initialize_element) :
	block_field_extractor_factory(0, block_offset, initialize_element, NULL),
	m_object_type((e_object_type)NONE),
	group_tag(group_tag)
{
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

long editor_get_object_index(e_object_type object_type, long scenario_datum_index)
{
	long object_index = NONE;

	if (IN_RANGE(object_type, 0, k_object_types_count - 1) && g_editor_object_indices[object_type] && IN_RANGE(scenario_datum_index, 0, g_editor_object_indices[object_type]->count - 1))
	{
		object_index = g_editor_object_indices[object_type]->element(scenario_datum_index);
	}

	return object_index;
}

void editor_orphan_object(e_object_type object_type, long scenario_datum_index)
{
	if (IN_RANGE(object_type, 0, k_object_types_count - 1) && g_editor_object_indices[object_type] && IN_RANGE(scenario_datum_index, 0, g_editor_object_indices[object_type]->count - 1))
	{
		g_editor_object_indices[object_type]->element(scenario_datum_index) = NONE;
	}
}

void editor_register_new_object(e_object_type object_type, long scenario_datum_index, long object_index)
{
	if (IN_RANGE(object_type, 0, k_object_types_count - 1) && g_editor_object_indices[object_type] && IN_RANGE(scenario_datum_index, 0, g_editor_object_indices[object_type]->count - 1))
	{
		long old_object_index = g_editor_object_indices[object_type]->element(scenario_datum_index);

		if (editor_structure_bsp_is_active() && old_object_index != NONE && object_try_and_get(old_object_index))
		{
			object_delete(old_object_index);
		}

		g_editor_object_indices[object_type]->element(scenario_datum_index) = object_index;
	}
}

bool scenario_block_field_extractor::can_display_field(tag_field const *field)
{
	bool result = true;

	if (m_object_type != NONE)
	{
		s_scenario_object const *scenario_object;

		switch (field->id)
		{
		case 'poin':
			result = TEST_FLAG(~0UL, m_object_type);
			break;
		case 'orie':
			result = TEST_FLAG(~0UL, m_object_type);
			break;
		case 'scal':
			result = TEST_FLAG(~FLAG(_object_type_sound_scenery), m_object_type);
			break;
		case 'mbsp':
			scenario_object = (s_scenario_object const *)get_address();
			result = scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_manual_flags;
			break;
		}
	}

	return result;
}

bool scenario_block_field_extractor::can_display_element(long index)
{
	s_scenario_object const *scenario_object = (s_scenario_object const *)get_element_address(index);
	bool result = m_object_type == NONE ||
		scenario_object->object.object_identifier.get_source() != _object_source_structure_object ||
		scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_manual_flags ||
		scenario_object_can_be_placed_in_active_bsp(m_object_type, scenario_object, editor_include_not_automatically_placed_objects ? FLAG(0) : 0);

	/* what cannot move belongs to the structure bsp in which it was placed */
	if (result &&
		m_object_type != NONE &&
		scenario_object->object.object_identifier.get_source() == _object_source_editor &&
		scenario_object->object.bsp_placement_policy == _scenario_object_bsp_placement_default &&
		!TEST_FLAG(FLAG(_object_type_biped) | FLAG(_object_type_vehicle) | FLAG(_object_type_weapon) | FLAG(_object_type_equipment) | FLAG(_object_type_garbage) | FLAG(_object_type_crate) | FLAG(_object_type_creature), m_object_type))
	{
		result = scenario_object->object.object_identifier.get_origin_bsp() == NONE ||
			scenario_object->object.object_identifier.get_origin_bsp() == global_structure_bsp_index_get();
	}

	return result;
}

void scenario_block_field_extractor::get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length)
{
	switch (field->id)
	{
	case 'name':
		{
			void *element = get_element_address(index);
			void const *address = offset_pointer(element, field_offset);
			long block_index = tag_field_get_block_index(field, address);

			if (block_index != NONE)
			{
				block_field_extractor::get_field_value_name(index, field, field_offset, name, maximum_length);
			}
			else
			{
				csstrnzcpy(name, L"~", maximum_length);
			}
		}
		break;

	default:
		block_field_extractor::get_field_value_name(index, field, field_offset, name, maximum_length);
		break;
	}
}

void scenario_block_field_extractor::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection)
{
	block_field_extractor::update(field, address, updater, selection);

	for (long index = selection.first_set_flag(); index != NONE; index = selection.next_set_flag(index))
	{
		synchronize_object(index);
	}
}

void scenario_block_field_extractor::delete_selection(delete_item_transaction const &transaction)
{
	for (long index = transaction.deleted_items.last_set_flag(); index != NONE; index = transaction.deleted_items.prev_set_flag(index))
	{
		long object_index = object_indices.element(index);

		if (object_try_and_get(object_index))
		{
			object_delete(object_index);
		}

		object_indices.delete_element(index);
	}

	block_field_extractor::delete_selection(transaction);
	synchronize_objects();
}

long scenario_block_field_extractor::index_from_object_index(long object_index)
{
	long index = std::find(object_indices.begin(), object_indices.end(), object_index) - object_indices.begin();

	if (!IN_RANGE(index, 0, (long)object_indices.size() - 1))
	{
		index = NONE;
	}

	return index;
}

void scenario_block_field_extractor::synchronize_object(long index)
{
	if (m_object_type != NONE)
	{
		long object_index = object_indices.element(index);

		object_indices.element(index) = object_placement_synchronize_object(object_index, m_object_type, index, editor_include_not_automatically_placed_objects);
	}
}

bool can_edit_scenario_object_type(s_scenario_object const *scenario_object)
{
	return !scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_type_bit);
}

bool can_edit_scenario_object_transform(s_scenario_object const *scenario_object)
{
	return !scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit);
}

bool can_edit_scenario_object_name(s_scenario_object const *scenario_object)
{
	return !scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_name_bit);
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

		case 'name':
			can_edit = can_edit_block_field(object_block, selection, can_edit_scenario_object_name);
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

void scenario_block_field_extractor::initialize_for_new_map()
{
	match_line_base(178);

	block_field_extractor::initialize_for_new_map();
	type_definition = m_object_type != NONE ? object_type_definition_get(m_object_type) : NULL;

	if (type_definition && type_definition->placement_tag_block_offset != NONE)
	{
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), m_object_type, NULL);

		match_warn(THIS_FILE, __LINE__Var + 8, get_tag_block()->matches_real_block(scenario_datums));
	}

	object_indices.resize(get_tag_block()->count());
	std::fill(object_indices.begin(), object_indices.end(), NONE);
}

void scenario_block_field_extractor::synchronize_objects()
{
	long count = get_count();
	block_interface_wrapper<s_scenario_object> const object_block(get_tag_block());
	long old_count = object_indices.size();

	object_indices.resize(count);

	if (editor_structure_bsp_is_active())
	{
		for (long index = 0; index < count; ++index)
		{
			s_scenario_object const *scenario_object = object_block.get_element(index);

			object_indices.element(index) = scenario_object->object.object_identifier.find_object_index();
			synchronize_object(index);
		}
	}
	else
	{
		for (long index = old_count; index < count; ++index)
		{
			object_indices.element(index) = NONE;
		}
	}
}

void scenario_block_field_extractor::dispose_from_old_map()
{
	object_indices.resize(0);
}

long scenario_block_field_extractor::add_item()
{
	long index = block_field_extractor::add_item();

	if (index != NONE)
	{
		s_scenario_object *scenario_object = (s_scenario_object *)get_element_address(index);

		scenario_object->header.name_index = NONE;

		if (has_object_type())
		{
			scenario_object->object.object_identifier.create_from_scenario(m_object_type, scenario_new_object_identifier(global_scenario_index, m_object_type));
			scenario_object->object.object_identifier.set_origin_bsp(global_structure_bsp_index_get());

			if (m_object_type == _object_type_scenery)
			{
				((s_scenario_scenery *)scenario_object)->scenery.havok_mopp_index = 0;
			}
		}

		object_indices.insert_element(index) = NONE;
	}

	return index;
}

scenario_block_field_extractor::scenario_block_field_extractor(field_information_extractor *parent, long block_offset, block_constant_data const &block_data, e_object_type object_type, unsigned long group_tag) :
	block_field_extractor(parent, 6, block_offset, block_data),
	m_object_type(object_type),
	group_tag(group_tag)
{
	match_line_base(151);

	if (has_object_type())
	{
		match_assert(THIS_FILE, __LINE__Var + 7, g_editor_object_indices[m_object_type]==NULL);

		g_editor_object_indices[m_object_type] = &object_indices;
	}
}

scenario_block_field_extractor::~scenario_block_field_extractor()
{
	match_line_base(166);

	if (has_object_type())
	{
		match_assert(THIS_FILE, __LINE__Var + 3, g_editor_object_indices[m_object_type]==&object_indices);

		g_editor_object_indices[m_object_type] = NULL;
	}
}

block_field_extractor *scenario_block_field_extractor_factory::create(field_information_extractor *parent)
{
	match_line_base(542);

	initialize_block_data(parent);

	block_field_extractor *field_extractor = NULL;

	if (editor_globals.no_render)
	{
		field_extractor = new block_field_extractor(parent, 6, block_offset, block_data);
	}
	else
	{
		field_extractor = new scenario_block_field_extractor(parent, block_offset, block_data, m_object_type, group_tag);
	}

	match_assert(THIS_FILE, __LINE__Var + 14, field_extractor);

	if (parent)
	{
		parent->add_child_info(field_extractor);
	}

	return field_extractor;
}
