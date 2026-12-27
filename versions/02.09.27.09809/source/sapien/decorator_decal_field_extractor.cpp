/* ---------- headers */

#include "stdafx.h"
#include "sapien/decorator_decal_field_extractor.h"

#include "decorators/decorator_brushes.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/decorator_brush_options.h"
#include "sapien/item_transactions.h"
#include "sapien/selection_updater.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	/* c_decorator_class_definition::get_type */
	k_decorator_class_type_projected_decal = 2
};

/* ---------- prototypes */

static bool projected_decal_is_selected(s_decorator_paint_options const &options);

/* ---------- code */

static bool projected_decal_is_selected(s_decorator_paint_options const &options)
{
	bool selected = false;
	scenario const *scenario = global_scenario_get();

	if (IN_RANGE(options.decorator_set_index, 0, scenario->decorator_palette.count - 1))
	{
		tag_reference const *decorator_set = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, options.decorator_set_index, tag_reference);

		if (decorator_set->index != NONE)
		{
			c_decorator_set_definition const *definition = c_decorator_set_definition::get(decorator_set->index);

			if (IN_RANGE(options.decorator_class_index, 0, definition->get_class_count() - 1) &&
				definition->get_class(options.decorator_class_index).get_type() == k_decorator_class_type_projected_decal)
			{
				selected = true;
			}
		}
	}

	return selected;
}

void c_decorator_decal_field_extractor::delete_selection(delete_item_transaction const &transaction)
{
	c_decorator_placement_definition &placement = const_cast<c_decorator_placement_definition &>(c_decorator_placement_definition::get());

	for (long index = transaction.deleted_items.last_set_flag(); index != NONE; index = transaction.deleted_items.prev_set_flag(index))
	{
		placement.delete_projected_decal(index);
	}
}

long c_decorator_decal_field_extractor::add_item()
{
	long index = NONE;

	if (projected_decal_is_selected(g_decorator_paint_options))
	{
		decorator_brush_set((byte)g_decorator_paint_options.decorator_set_index, (byte)g_decorator_paint_options.decorator_class_index, (char)g_decorator_paint_options.decorator_permutation_index);
		index = get_tag_block()->add_element();
	}

	return index;
}

tag_field const *c_decorator_decal_field_extractor::get_fields()
{
	return g_decorator_paint_options_fields;
}

void *c_decorator_decal_field_extractor::get_address()
{
	return &g_decorator_paint_options;
}

bool c_decorator_decal_field_extractor::can_display_field(tag_field const *field)
{
	return decorator_placements_can_be_edited() ? field->id == 'dset' || field->id == 'crap' : decorator_paint_option_can_be_displayed(field);
}

void c_decorator_decal_field_extractor::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection)
{
	field_extractor_base::update(field, address, updater, selection);
	decorator_brush_set((byte)g_decorator_paint_options.decorator_set_index, (byte)g_decorator_paint_options.decorator_class_index, (char)g_decorator_paint_options.decorator_permutation_index);
}

void c_decorator_decal_field_extractor::activate()
{
	g_decorator_paint_options.mode = _decorator_paint_mode_projected_decals;
}

void c_decorator_decal_field_extractor::deactivate()
{
	g_decorator_paint_options.mode = _decorator_paint_mode_none;
}

c_decorator_decal_field_extractor_factory::c_decorator_decal_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function) :
	block_field_extractor_factory(active_commands, block_offset, initialize_function, name_function)
{
}

block_field_extractor *c_decorator_decal_field_extractor_factory::create(field_information_extractor *parent)
{
	initialize_block_data(parent);

	c_decorator_decal_field_extractor *extractor = new c_decorator_decal_field_extractor(parent, active_commands, block_offset, block_data);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
