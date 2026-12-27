/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "cache/cache_files.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/widget_types.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\objects\\widgets\\widgets.cpp"

#define WIDGET_SCREEN_PIXELS 640.0f

/* ---------- macros */

#define widget_get(index) (DATUM_GET(widget_data, index, widget_datum))

/* ---------- types */

struct widget_datum
{
	short identifier;
	short type;
	long type_datum_index;
	long next_widget_index;
};

/* ---------- globals */

s_data_array *widget_data;

/* ---------- public code */

void widgets_initialize(void)
{
	widget_data = data_new("widget", MAXIMUM_WIDGETS_PER_MAP, sizeof(widget_datum), 0, THIS_FILE, 58, g_gamestate_allocation);
	match_assert(THIS_FILE, 59, widget_data);

	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		match_assert(THIS_FILE, 68, type_definition->group_tag);
		if (type_definition->initialize)
		{
			type_definition->initialize();
		}
	}
}

void widgets_initialize_for_new_map(void)
{
	data_make_valid(widget_data);

	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->initialize_for_new_map)
		{
			type_definition->initialize_for_new_map();
		}
	}
}

void widgets_dispose_from_old_map(void)
{
	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->dispose_from_old_map)
		{
			type_definition->dispose_from_old_map();
		}
	}

	data_make_invalid(widget_data);
}

void widgets_dispose(void)
{
	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->dispose)
		{
			type_definition->dispose();
		}
	}
}

void widgets_new(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	short index;

	object->object.first_widget_index = NONE;

	for (index = 0; index < object_definition->object.widgets.count; index++)
	{
		object_definition_widget *object_definition_widget = TAG_BLOCK_GET_ELEMENT(&object_definition->object.widgets, index, struct object_definition_widget);
		short type = tag_group_to_widget_type(object_definition_widget->type.group_tag);

		if (type != NONE && object_definition_widget->type.index != NONE)
		{
			widget_type_definition *type_definition = widget_type_definition_get(type);
			long widget_index = datum_new(widget_data);

			if (widget_index != NONE)
			{
				widget_datum *widget = widget_get(widget_index);

				widget->type = type;

				if (type_definition->new_proc)
				{
					widget->type_datum_index = type_definition->new_proc(object_definition_widget->type.index, object_index);
					if (widget->type_datum_index != NONE)
					{
						widget->next_widget_index = object->object.first_widget_index;
						object->object.first_widget_index = widget_index;
					}
					else
					{
						datum_delete(widget_data, widget_index);
					}
				}
				else
				{
					widget->next_widget_index = object->object.first_widget_index;
					object->object.first_widget_index = widget_index;
					widget->type_datum_index = NONE;
				}
			}
		}
	}
}

void widgets_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	long widget_index = object->object.first_widget_index;

	while (widget_index != NONE)
	{
		widget_datum *widget = widget_get(widget_index);
		widget_type_definition *type_definition = widget_type_definition_get(widget->type);
		long next_widget_index = widget->next_widget_index;

		if (widget->type_datum_index != NONE)
		{
			match_assert(THIS_FILE, 203, type_definition->delete_proc);
			type_definition->delete_proc(widget->type_datum_index);
		}

		datum_delete(widget_data, widget_index);
		widget_index = next_widget_index;
	}

	object->object.first_widget_index = NONE;
}

void widget_delete_type_datum(long object_index, long type_datum_index)
{
	if (type_datum_index != NONE)
	{
		object_datum *object = object_get(object_index);
		long widget_index = object->object.first_widget_index;

		if (widget_index != NONE)
		{
			widget_datum *first_widget = widget_get(widget_index);

			if (first_widget->type_datum_index == type_datum_index)
			{
				widget_type_definition *type_definition = widget_type_definition_get(first_widget->type);
				long next_widget_index = first_widget->next_widget_index;

				object->object.first_widget_index = next_widget_index;

				if (first_widget->type_datum_index != NONE)
				{
					match_assert(THIS_FILE, 239, type_definition->delete_proc);
					type_definition->delete_proc(first_widget->type_datum_index);
				}

				datum_delete(widget_data, widget_index);
			}
			else
			{
				while (widget_index != NONE)
				{
					widget_datum *widget = widget_get(widget_index);
					long next_widget_index = widget->next_widget_index;

					if (next_widget_index != NONE)
					{
						widget_datum *next_widget = widget_get(next_widget_index);

						if (next_widget->type_datum_index == type_datum_index)
						{
							widget->next_widget_index = next_widget->next_widget_index;

							{
								widget_type_definition *next_type_definition = widget_type_definition_get(next_widget->type);

								if (next_widget->type_datum_index != NONE)
								{
									match_assert(THIS_FILE, 265, next_type_definition->delete_proc);
									next_type_definition->delete_proc(next_widget->type_datum_index);
								}

								datum_delete(widget_data, next_widget_index);
							}

							widget_index = NONE;
						}
						else
						{
							widget_index = next_widget_index;
						}
					}
					else
					{
						widget_index = NONE;
					}
				}
			}
		}
	}
}

bool widgets_need_lighting(long widget_index)
{
	bool result = false;

	while (widget_index != NONE)
	{
		widget_datum *widget = widget_get(widget_index);
		widget_type_definition *type_definition = widget_type_definition_get(widget->type);

		if (type_definition->needs_lighting)
		{
			result = true;
			break;
		}

		widget_index = widget->next_widget_index;
	}

	return result;
}

bool widgets_render_build_default(long shader_index, short collection_type, long level_of_detail, long render_layer, long pass_index, long user_data, s_rendered_geometry *rendered_geometry)
{
	bool result;

	match_assert(THIS_FILE, 321, rendered_geometry);

	rendered_geometry->geometry_type = _rendered_geometry_type_widget;
	rendered_geometry->secondary_sort_key = NONE;
	rendered_geometry->primary_sort_key = NONE;
#ifdef _XBOX
	rendered_geometry->implementation_index = (byte)rasterizer_xbox_get_default_shader_implementation_index(shader_index, level_of_detail, pass_index, render_layer, true, false);

	if (render_layer == _render_layer_lightmap_indirect)
	{
		if (render_default_lighting)
		{
			rendered_geometry->implementation_index = 3;
		}
		else
		{
			rendered_geometry->implementation_index = 2;
		}
	}
	else if (render_layer == _render_layer_shadow_buffer_generate)
	{
		rendered_geometry->implementation_index = (byte)render_light_get_implementation_shadow_buffer_generate(true, false);
	}

	result = rendered_geometry->implementation_index != UNSIGNED_CHAR_MAX;
	if (result)
	{
		rendered_geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, render_layer, pass_index, 0);
		rendered_geometry->vertex_shader_class = _vertex_shader_class_worldspace;
		rendered_geometry->extern_info = NULL;
	}
#else
	rendered_geometry->implementation_index = UNSIGNED_CHAR_MAX;
	result = false;
#endif

	return result;
}

void widgets_submit(short collection_type, long object_index, unsigned long flags)
{
	static profile_section widgets_submit_section = { "render_widgets", NONE, true };
	object_datum *object = object_get(object_index);
	long widget_index = object->object.first_widget_index;

	profile_enter(widgets_submit_section);

	while (widget_index != NONE)
	{
		widget_datum *widget = widget_get(widget_index);
		widget_type_definition *type_definition = widget_type_definition_get(widget->type);
		bool should_render = (collection_type != _visibility_collection_type_lightmap_shadow || (flags & FLAG(_visible_item_shadow_casting_bit)))
			&& (collection_type != _visibility_collection_type_light || (flags & FLAG(_visible_item_lit_bit)));

		if (should_render)
		{
			if (type_definition->render_opaque_proc)
			{
				render_submit_shader_and_part_to_primitive(
					collection_type,
					type_definition->get_shader_index_proc(widget->type_datum_index),
					NONE,
					WIDGET_SCREEN_PIXELS,
					widgets_render_build_default,
					type_definition->render_opaque_proc,
					type_definition->render_transparent_proc,
					NONE,
					widget->type_datum_index,
					&object->object.bounding_sphere_center,
					NULL);
			}

			if (type_definition->render_submit_proc)
			{
				type_definition->render_submit_proc(collection_type, widget->type_datum_index);
			}
		}

		widget_index = widget->next_widget_index;
	}

	profile_exit(widgets_submit_section);
}

void widgets_render(long object_index)
{
	static profile_section widgets_render_section = { "render_widgets", NONE, true };
	object_datum *object = object_get(object_index);
	long widget_index = object->object.first_widget_index;

	profile_enter(widgets_render_section);

	while (widget_index != NONE)
	{
		widget_datum *widget = widget_get(widget_index);
		widget_type_definition *type_definition = widget_type_definition_get(widget->type);

		if (type_definition->render_proc)
		{
			type_definition->render_proc(object_index, widget->type_datum_index);
		}

		widget_index = widget->next_widget_index;
	}

	profile_exit(widgets_render_section);
}

void widgets_update(real dt)
{
	static profile_section widgets_update_section = { "widgets_update", NONE, true };

	profile_enter(widgets_update_section);

	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->update)
		{
			type_definition->update(dt);
		}
	}

	profile_exit(widgets_update_section);
}
