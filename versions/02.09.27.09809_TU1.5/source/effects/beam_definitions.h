#ifndef __BEAM_DEFINITIONS_H__
#define __BEAM_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct s_rendered_geometry;

/* ---------- classes */

/* A beam of an effect. It is not a thing of its own: the effect draws it anew in every frame. */
class c_beam_definition
{
public:
	static void begin_window(void);
	void render(real age, real_matrix4x3 const *matrix) const;

	short get_location_index(void) const
	{
		return m_location_index;
	}

private:
	static void render_transparent(unsigned char *user_data);
	static bool build_geometry(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry);
	static void render_geometry(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry);
	void render_internal(real_point3d const &position, real_vector3d const &direction, real age, long level_of_detail, long layer_index, long pass_index, long beam_index) const;

	tag_reference m_shader;
	short m_location_index;
	byte unknownA[0x2];
	c_function_definition m_color;
	c_function_definition m_alpha;
	c_function_definition m_width;
	c_function_definition m_length;
	c_function_definition m_yaw;
	c_function_definition m_pitch;
};

/* ---------- globals */

extern bool render_debug_beams;

#endif // __BEAM_DEFINITIONS_H__
