#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\widgets.cpp"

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
	widget_data = data_new("widget", MAXIMUM_WIDGETS_PER_MAP, sizeof(widget_datum), 0, THIS_FILE, 55, g_gamestate_allocation);
	match_assert(THIS_FILE, 56, widget_data);

	for (short type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		widget_type_definition *type_definition = widget_type_definition_get(type);

		match_assert(THIS_FILE, 65, type_definition->group_tag);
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
		object_definition_widget *object_definition_widget = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 142, object_definition)->object.widgets, index, struct object_definition_widget);
		match_assert(THIS_FILE, 143, object_definition_widget);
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
			match_assert(THIS_FILE, 202, type_definition->delete_proc);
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
					match_assert(THIS_FILE, 238, type_definition->delete_proc);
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
									match_assert(THIS_FILE, 264, next_type_definition->delete_proc);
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
