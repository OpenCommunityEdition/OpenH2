#ifndef __WIDGET_TYPES_H__
#define __WIDGET_TYPES_H__
#pragma once

/* ---------- headers */

#include "objects/widgets/antenna.h"
#include "objects/widgets/cloth.h"
#include "objects/widgets/liquid.h"
#include "objects/widgets/widgets.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define WIDGET_TYPES_H "e:\\h2v\\main\\source\\objects\\widgets\\widget_types.h"

/* ---------- types */

struct widget_type_definition
{
	unsigned long group_tag;
	bool needs_lighting;
	void (*initialize)(void);
	void (*initialize_for_new_map)(void);
	void (*dispose_from_old_map)(void);
	void (*dispose)(void);
	long (*new_proc)(long definition_index, long object_index);
	void (*delete_proc)(long type_datum_index);
	void (*update)(real dt);
	void (*render_proc)(long object_index, long type_datum_index);
	void (*render_opaque_proc)(long shader_index, short collection_type, long level_of_detail, long render_layer, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry);
	void (*render_transparent_proc)(byte *user_data);
	long (*get_shader_index_proc)(long type_datum_index);
	void (*render_submit_proc)(short collection_type, long type_datum_index);
};

/* ---------- globals */

static widget_type_definition widget_type_definitions[NUMBER_OF_WIDGET_TYPES] =
{
	{
		ANTENNA_DEFINITION_TAG,
		false,
		antennas_initialize,
		antennas_initialize_for_new_map,
		antennas_dispose_from_old_map,
		antennas_dispose,
		antenna_new,
		antenna_delete,
		antennas_update,
		antenna_render,
		NULL,
		NULL,
		NULL,
		antennas_render_submit
	},
	{
		CLOTH_DEFINITION_TAG,
		false,
		cloth_initialize,
		cloth_initialize_for_new_map,
		cloth_dispose_from_old_map,
		cloth_dispose,
		cloth_new,
		cloth_delete,
		cloth_update,
		cloth_render,
		cloth_render_opaque,
		cloth_render_transparent,
		cloth_get_shader_index,
		cloth_render_submit
	},
	{
		LIQUID_DEFINITION_TAG,
		false,
		liquid_initialize,
		liquid_initialize_for_new_map,
		liquid_dispose_from_old_map,
		liquid_dispose,
		liquid_new,
		liquid_delete,
		liquid_update
	}
};

/* ---------- inline code */

static widget_type_definition *widget_type_definition_get(short type)
{
	match_assert(WIDGET_TYPES_H, 250, type>=0 && type<NUMBER_OF_WIDGET_TYPES);

	return &widget_type_definitions[type];
}

static short tag_group_to_widget_type(unsigned long group_tag)
{
	short result = NONE;
	short type;

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		if (widget_type_definitions[type].group_tag == group_tag)
		{
			result = type;
			break;
		}
	}

	return result;
}

#endif // __WIDGET_TYPES_H__
