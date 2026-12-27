/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/color_table_group.h"

/* ---------- globals */

TAG_BLOCK(color_block, MAXIMUM_COLORS_PER_COLOR_TABLE_GROUP, sizeof(struct color_table_color), NULL, NULL, NULL)
{
	{_field_string, "name^"},
	{_field_real_argb_color, "color"},
	{_field_terminator}
};

TAG_REFERENCE_DEFINITION(global_color_table_reference, COLOR_TABLE_GROUP_TAG);

TAG_GROUP(color_table, COLOR_TABLE_GROUP_TAG, COLOR_TABLE_GROUP_VERSION, sizeof(struct color_table), 0, NONE, NULL)
{
	{_field_block, "colors", &color_block},
	{_field_terminator}
};
