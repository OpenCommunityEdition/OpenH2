/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_vertex_shader_definitions.cpp"

enum
{
	k_maximum_cached_vertex_shaders = 2000
};

#ifdef TAG_BUILD
/* ---------- prototypes */

static bool vertex_shader_classification_postprocess(void *block, void *element, bool for_editor);
static wchar_t *vertex_shader_classification_format(long tag_index, tag_block *block, long index, wchar_t *buffer, long buffer_size);

/* ---------- definitions */

static TAG_DATA_DEFINITION(compiled_shader_block, 0, 0, c_vertex_shader_classification::k_maximum_vertex_shader_size, NULL, NULL);

static TAG_DATA_DEFINITION(code_block, 6, 0, UNSIGNED_SHORT_MAX, NULL, NULL);

TAG_BLOCK_NAMED(vertex_shader_classification_block, "classification", c_vertex_shader_definition::k_vertex_shader_classification_count, sizeof(c_vertex_shader_classification), vertex_shader_classification_postprocess, vertex_shader_classification_format, NULL)
{
	FIELD_PAD(4),
	{ _field_data, "compiled shader", &compiled_shader_block },
	{ _field_data, "code", &code_block },
	FIELD_TERMINATOR
};

TAG_ENUM(vertex_shader_platform_enum, 2)
{
	"pc",
	"xbox"
};

TAG_GROUP(vertex_shader, VERTEX_SHADER_DEFINITION_TAG, 1, sizeof(c_vertex_shader_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_enum, "platform", &vertex_shader_platform_enum },
	FIELD_PAD(2),
	{ _field_block, "geometry classifications", &vertex_shader_classification_block },
	{ _field_long_integer, "output swizzles" },
	FIELD_TERMINATOR
};

#endif
/* ---------- globals */

/* the classifications that have a Direct3D vertex shader */
static long g_cached_vertex_shader_count;
static c_vertex_shader_classification *g_cached_vertex_shaders[k_maximum_cached_vertex_shaders];

/* ---------- code */

#ifdef TAG_BUILD
static bool vertex_shader_classification_postprocess(void *block, void *element, bool for_editor)
{
	/* only the editors keep the source of the shader */
	if (!for_editor)
	{
		c_vertex_shader_classification *classification = (c_vertex_shader_classification *)element;

		tag_data_resize(&classification->m_code, 0);
	}

	return true;
}

static wchar_t *vertex_shader_classification_format(long tag_index, tag_block *block, long index, wchar_t *buffer, long buffer_size)
{
	char const *k_geometry_classification_names[c_vertex_shader_definition::k_vertex_shader_classification_count]=
	{
		"world",
		"rigid",
		"rigid boned",
		"skinned 1 bone",
		"skinned 2 bone",
		"skinned 3 bone",
		"skinned 4 bone",
		"screen",
		"parallel",
		"perpendicular",
		"vertical",
		"horizontal"
	};

	match_assert(THIS_FILE, 84, index>=0 && index<NUMBEROF(k_geometry_classification_names));

	return csstrnzcpy(buffer, c_string_resource(k_geometry_classification_names[index]).c_str(), buffer_size);
}

void c_vertex_shader_classification::set_shader(void const *shader, unsigned long size_in_bytes, char const *code, long code_size)
{
	match_assert(THIS_FILE, 144, shader!=NULL);
	match_assert(THIS_FILE, 145, size_in_bytes<=k_maximum_vertex_shader_size);

	tag_data_resize(&m_compiled_shader, size_in_bytes);
	if (size_in_bytes>0)
	{
		csmemcpy(tag_data_get_address(&m_compiled_shader), shader, size_in_bytes);
	}

	tag_data_resize(&m_code, code_size);
	if (code_size>0)
	{
		csmemcpy(tag_data_get_address(&m_code), code, code_size);
	}
}

void c_vertex_shader_classification::clear(void)
{
	m_handle = NULL;
	tag_data_resize(&m_compiled_shader, 0);
	tag_data_resize(&m_code, 0);
}

void c_vertex_shader_definition::set_classification_count(unsigned long count)
{
	match_assert(THIS_FILE, 184, count<=k_vertex_shader_classification_count);

	tag_block_resize(&m_classifications, count);
}

#endif
void c_vertex_shader_definition::dispose_handles(void)
{
	for (long index = 0; index < g_cached_vertex_shader_count; index++)
	{
		if (g_cached_vertex_shaders[index]->m_handle)
		{
			g_cached_vertex_shaders[index]->m_handle->Release();
			g_cached_vertex_shaders[index]->m_handle = NULL;
		}
	}

	g_cached_vertex_shader_count = 0;
}

void c_vertex_shader_classification::create_handle(void)
{
	match_assert(THIS_FILE, 204, m_handle == NULL);

	unsigned long const *tokens = (unsigned long const *)tag_data_get_pointer(&m_compiled_shader, 0, m_compiled_shader.size);

	m_handle = rasterizer_create_vertex_shader(tokens);
	if (m_handle)
	{
		if (g_cached_vertex_shader_count >= k_maximum_cached_vertex_shaders)
		{
			error(_error_silent, "### ERROR out of room to cache vertex shaders - resources will be leaked!");
		}
		else
		{
			g_cached_vertex_shaders[g_cached_vertex_shader_count] = this;
			g_cached_vertex_shader_count++;
		}
	}
}
