/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_pixel_shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_pixel_shader_definitions.cpp"

/* ---------- definitions */

static TAG_DATA_DEFINITION(compiled_pixel_shader_block, 0, 0, c_pixel_shader_definition::k_maximum_pixel_shader_size, NULL, NULL);

TAG_GROUP(pixel_shader, PIXEL_SHADER_DEFINITION_TAG, 1, sizeof(c_pixel_shader_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_PAD(4),
	{ _field_data, "compiled_shader", &compiled_pixel_shader_block },
	FIELD_TERMINATOR
};

/* ---------- code */

void c_pixel_shader_definition::set_shader(void const *code_bytes, long code_size)
{
	match_assert(THIS_FILE, 36, code_bytes);
	match_assert(THIS_FILE, 37, code_size <= k_maximum_pixel_shader_size);

	tag_data_resize(&m_compiled_shader, code_size);
	if (code_size)
	{
		csmemcpy(tag_data_get_address(&m_compiled_shader), code_bytes, code_size);
	}
}
