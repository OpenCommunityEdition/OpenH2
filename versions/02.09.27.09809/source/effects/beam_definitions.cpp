/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "effects/beam_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

#ifdef TAG_BUILD
#include "effects/effect_definitions.h"
#endif

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\effects\\beam_definitions.cpp"

enum
{
	k_maximum_queued_beams = 64,

	/* The first of the constants that hold the axes of the particles. */
	k_beam_axes_register = 78
};

#ifdef TAG_BUILD
enum
{
	k_kilo = 1024
};
#endif

/* ---------- types */

/* Beams are drawn later than the effects ask for it, so everything needed until then is kept here. */
struct s_queued_beam
{
	c_beam_definition const *definition;
	real_point3d position;
	real_vector3d direction;
	real age;
};

/* ---------- globals */

bool render_debug_beams = true;

static shader_extern_info g_beam_extern_info;
static long g_queued_beam_count;
static s_queued_beam g_queued_beams[k_maximum_queued_beams];

/* ---------- prototypes */

static real beam_shader_context_function(long context, string_id name);

#ifdef TAG_BUILD
static void beam_function_initialize(c_function_definition *function, real minimum, real maximum);

extern tag_reference_definition global_shader_reference;

TAG_BLOCK_CONSTRUCTED(extern, beam_block, "beam_block", k_kilo, sizeof(c_beam_definition), NULL, NULL, c_beam_definition::construct, NULL)
{
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_short_block_index, "location", &effect_locations_block },
	FIELD_PAD(2),
	FIELD_EXPLANATION("COLOR", "tint color of the beam"),
	{ _field_struct, "color", &color_function_struct },
	FIELD_EXPLANATION("ALPHA", "how much to fade out beam"),
	{ _field_struct, "alpha", &scalar_function_struct },
	FIELD_EXPLANATION("WIDTH", "how wide in world units"),
	{ _field_struct, "width", &scalar_function_struct },
	FIELD_EXPLANATION("LENGTH", "how long in world units"),
	{ _field_struct, "length", &scalar_function_struct },
	FIELD_EXPLANATION("YAW", "rotate the marker"),
	{ _field_struct, "yaw", &scalar_function_struct },
	FIELD_EXPLANATION("PITCH", "rotate the marker"),
	{ _field_struct, "pitch", &scalar_function_struct },
	FIELD_TERMINATOR
};
#endif

/* ---------- code */

void c_beam_definition::begin_window(void)
{
	g_queued_beam_count = 0;
	initialize_default_shader_extern_info(&g_beam_extern_info);
	g_beam_extern_info.context_interface = beam_shader_context_function;
}

static real beam_shader_context_function(
	long context,
	string_id name)
{
	real result = 0.0f;

	match_assert(THIS_FILE, 51, context>=0 && context<g_queued_beam_count);

	switch (name)
	{
	case _string_id_age:
		result = g_queued_beams[context].age;
		break;
	}

	return result;
}

void c_beam_definition::render(
	real age,
	real_matrix4x3 const *matrix) const
{
	if (m_shader.index != NONE && g_queued_beam_count < k_maximum_queued_beams)
	{
		unsigned long available_layer_flags = shader_get_available_layers(m_shader.index, 0);
		s_queued_beam *pending_beam = &g_queued_beams[g_queued_beam_count];
		real yaw = m_yaw.map_to_output_range(m_yaw.evaluate(age, 0.0f)) * k_degrees_to_radians;
		real pitch = m_pitch.map_to_output_range(m_pitch.evaluate(age, 0.0f)) * k_degrees_to_radians;

		pending_beam->definition = this;
		pending_beam->position = matrix->position;
		pending_beam->direction = matrix->forward;
		pending_beam->age = age;

		if (!realcmp(pitch, 0.0f) || !realcmp(yaw, 0.0f))
		{
			real_matrix3x3 rotate_matrix;

			matrix3x3_from_angles(&rotate_matrix, yaw, pitch, 0.0f);
			matrix3x3_transform_vector(&rotate_matrix, &pending_beam->direction, &pending_beam->direction);
		}

		if (render_debug_beams)
		{
			render_debug_vector(false, &pending_beam->position, &pending_beam->direction, 0.5f, global_real_argb_blue);
		}

		if (available_layer_flags & FLAG(_render_layer_transparent))
		{
			s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

			if (node)
			{
				real_vector3d forward;
				long *beam_index = (long *)node->render_func_data;

				*beam_index = g_queued_beam_count;
				vector_from_points3d(&global_window_parameters.camera.position, &pending_beam->position, &forward);
				node->sort_layer = _transparent_sort_layer_default;
				node->sort_order = m_shader.index;
				node->render_func = render_transparent;
				node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
				node->centroid = pending_beam->position;

				if (rasterizer_debug_options.karma_events_detailed)
				{
					csnzprintf(node->name, sizeof(node->name), "geometry %s", tag_name_strip_path(tag_get_name(m_shader.index)));
				}
			}
		}

		if (available_layer_flags & ~FLAG(_render_layer_transparent))
		{
			render_submit_dynamic_geometry(get_render_primitive_list_index(0, false, false), m_shader.index, 10000.0f, 5, NONE,
				(unsigned long)NONE, 0, build_geometry, render_geometry, g_queued_beam_count);
		}

		g_queued_beam_count++;
	}
}

void c_beam_definition::render_transparent(
	unsigned char *user_data)
{
	s_queued_beam const *pending_beam = &g_queued_beams[*(long *)user_data];
	long pass_count = shader_get_pass_count(pending_beam->definition->m_shader.index, 0, _render_layer_transparent);

	for (long pass_index = 0; pass_index < pass_count; pass_index++)
	{
		pending_beam->definition->render_internal(pending_beam->position, pending_beam->direction, pending_beam->age, 0, _render_layer_transparent, pass_index, *(long *)user_data);
	}
}

bool c_beam_definition::build_geometry(
	long shader_index,
	short lightmap_instance_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry *rendered_geometry)
{
	rendered_geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, 0);
	rendered_geometry->geometry_type = _rendered_geometry_type_particle;
	rendered_geometry->implementation_index = 0;
	rendered_geometry->vertex_shader_class = _vertex_shader_class_particle_axis_aligned;
	rendered_geometry->extern_info = &g_beam_extern_info;
	rendered_geometry->primary_sort_key = NONE;
	rendered_geometry->secondary_sort_key = NONE;

	return rasterizer_vertex_shader_classification_exists(rendered_geometry->pass_implementation->vertex_shader_index, rendered_geometry->vertex_shader_class);
}

void c_beam_definition::render_geometry(
	long shader_index,
	short lightmap_instance_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry const *rendered_geometry)
{
	s_queued_beam const *pending_beam = &g_queued_beams[user_data];

	pending_beam->definition->render_internal(pending_beam->position, pending_beam->direction, pending_beam->age, level_of_detail, layer_index, pass_index, user_data);
}

void c_beam_definition::render_internal(
	real_point3d const &position,
	real_vector3d const &direction,
	real age,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long beam_index) const
{
#ifdef _XBOX
	s_shader_pass_postprocess_implementation_new const *postprocess_implementation = shader_get_pass_implementation(m_shader.index, level_of_detail, layer_index, pass_index, 0);
	real_argb_color color;
	real_vector4d texcoord_expander;
	real_vector4d corner_expander;
	real_vector4d axes[3];
	real width;
	real height;

	width = m_width.evaluate(age, 0.0f);
	height = m_length.evaluate(age, 0.0f);
	width = m_width.map_to_output_range(width);
	height = m_length.map_to_output_range(height);
	m_color.evaluate_color(m_color.evaluate(age, 0.0f), &color.rgb);
	color.alpha = m_alpha.map_to_output_range(m_alpha.evaluate(age, 0.0f));
	color.alpha = PIN(color.alpha, 0.0f, 1.0f);
	color.red = PIN(color.red, 0.0f, 1.0f);
	color.green = PIN(color.green, 0.0f, 1.0f);
	color.blue = PIN(color.blue, 0.0f, 1.0f);
	set_real_vector4d(&texcoord_expander, 0.0f, 0.0f, 1.0f, 1.0f);
	set_real_vector4d(&corner_expander, 0.0f, -width * 0.5f, height, width);

	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);

	axes[0].i = 1.0f;
	axes[0].j = 0.0f;
	axes[0].k = 0.0f;
	axes[0].l = 0.0f;
	axes[1].i = 0.0f;
	axes[1].j = 1.0f;
	axes[1].k = 0.0f;
	axes[1].l = 0.0f;
	axes[2].i = 0.0f;
	axes[2].j = 0.0f;
	axes[2].k = 1.0f;
	axes[2].l = 0.0f;
	D3DDevice::SetVertexShaderConstant(k_beam_axes_register, axes, NUMBEROF(axes));

	g_beam_extern_info.context = beam_index;
	rasterizer_shader_signal_new_extern_info(&g_beam_extern_info);
	rasterizer_shader_submit(m_shader.index, level_of_detail, layer_index, pass_index, 0, 10000.0f);
	rasterizer_synchronize_textures();
	rasterizer_submit_vertex_shader(postprocess_implementation->vertex_shader_index, _vertex_shader_class_particle_axis_aligned);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_particle_drawprim);
	rasterizer_upload_particle_system_constants();
	rasterizer_particle_group_setup();
	rasterizer_particle_group_add_directed(&position, &direction, 1.0f, 0.0f, real_argb_color_to_pixel32(&color), 0.0f, 0, &texcoord_expander, &texcoord_expander, &corner_expander);
#endif
}

#ifdef TAG_BUILD
static void beam_function_initialize(
	c_function_definition *function,
	real minimum,
	real maximum)
{
	function->set_function_type(1);
	function->set_ranged(!realcmp(minimum, maximum));
	function->set_clamp_range_min(minimum);
	function->set_clamp_range_max(maximum);
}

void c_beam_definition::construct(
	c_beam_definition *beam)
{
	beam_function_initialize(&beam->m_color, 0.0f, 0.0f);
	beam->m_color.set_color_graph_type(1);
	beam->m_color.set_color(0, (unsigned long)NONE);
	beam->m_color.set_color(1, (unsigned long)NONE);
	beam->m_color.set_color(2, (unsigned long)NONE);
	beam->m_color.set_color(3, (unsigned long)NONE);
	beam_function_initialize(&beam->m_alpha, 1.0f, 1.0f);
	beam_function_initialize(&beam->m_width, 0.2f, 0.2f);
	beam_function_initialize(&beam->m_length, 1.0f, 1.0f);
	beam_function_initialize(&beam->m_yaw, 0.0f, 0.0f);
	beam_function_initialize(&beam->m_pitch, 0.0f, 0.0f);
}
#endif
