/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/players.h"
#include "math/random_math.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_cameras.h"
#include "render/render_weather.h"
#include "render/weather_system_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#include "cseries/system_headers.h"

/* ---------- constants */

enum
{
	k_maximum_visible_weather_systems = 16,
	k_background_plate_texture_offset_register = -75,
	MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE = 32,
	_weather_vertex_color_register = 1
};

#define k_maximum_weather_distance 32767.0f

#define THIS_FILE "\\halo2\\source\\render\\render_weather.cpp"

/* ---------- types */

struct s_background_plate_vertex
{
	real_vector4d position;
	real_point2d texcoord;
	real_point2d plate_texcoords[k_background_plate_count];
};

/* ---------- prototypes */

#ifdef _XBOX
static bool point_in_polyhydron(structure_weather_polyhedron *polyhedron, real_point3d const *point);
static unsigned long FtoDW(real value);
#endif

/* ---------- globals */

bool c_weather_renderer::m_render_weather_enable = true;
real c_weather_renderer::m_elapsed_time_last_frame;
real c_weather_renderer::m_timer;

real c_weather_scripting::m_current_intensity = 1.0f;
real c_weather_scripting::m_target_intensity = 1.0f;
weather_state c_weather_scripting::m_current_state;
weather_scripting_action c_weather_scripting::m_current_action;
real c_weather_scripting::m_intensity_incr;
weather_persistant_data *c_weather_scripting::m_save_game_data;

/* Particles closer to the camera than 0.2 world units fade out. */
static real const k_particle_fade_distance_squared = 0.2f * 0.2f;

static profile_section weather_particle_system_update = { "weather_particle_system_update", NONE, true };

/* ---------- code */

#ifdef _XBOX

void c_weather_renderer::initialize()
{
	structure_bsp *bsp = global_structure_bsp_get();

	for (long weather_palette_index = 0; weather_palette_index < bsp->weather_palette.count; weather_palette_index++)
	{
		structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&bsp->weather_palette, weather_palette_index, structure_weather_palette_entry);

		if (entry->weather_system.index != NONE)
		{
			c_weather_system *weather_system = weather_system_definition_get(entry->weather_system.index);

			weather_system->reset();
		}
	}

	c_weather_scripting::initialize();
	m_timer = 0.0f;
}

void c_weather_renderer::render_weather()
{
	if (!m_render_weather_enable)
	{
		return;
	}

	rasterizer_profile_begin(_rasterizer_profile_weather);
	rasterizer_profile_insert_section_begin("weather", NULL);

	long window_index = global_window_parameters.window_index;

	if (window_index == 0)
	{
		double time = rasterizer_time_get();

		if (m_timer != 0.0f)
		{
			m_elapsed_time_last_frame = (real)(time - m_timer);
			if (m_elapsed_time_last_frame < 0.0f)
			{
				m_elapsed_time_last_frame = 0.0f;
			}
		}
		else
		{
			m_elapsed_time_last_frame = 0.0f;
		}

		m_timer = (real)time;
		c_weather_scripting::update(m_elapsed_time_last_frame);
	}

	if (c_weather_scripting::get_weather_state() == _weather_state_on)
	{
		structure_bsp *bsp = global_structure_bsp_get();
		bool visible[k_maximum_visible_weather_systems];
		real distances[k_maximum_visible_weather_systems];

		csmemset(visible, 0, sizeof(visible));
		for (long i = 0; i < k_maximum_visible_weather_systems; i++)
		{
			distances[i] = k_maximum_weather_distance;
		}

		if (bsp->weather_palette.count > 0)
		{
			c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
			location const *camera_location = collection->get_location();
			long camera_cluster_index = camera_location->cluster_index;

			if (camera_cluster_index != NONE)
			{
				structure_cluster *camera_cluster = TAG_BLOCK_GET_ELEMENT(&bsp->clusters, camera_cluster_index, structure_cluster);
				c_index_collection *clusters = collection->get_clusters();

				for (long i = 0; i < clusters->get_count(); i++)
				{
					long cluster_index = clusters->get_item((short)i);
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&bsp->clusters, cluster_index, structure_cluster);

					if (cluster->weather_palette_index != NONE)
					{
						structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&bsp->weather_palette, cluster->weather_palette_index, structure_weather_palette_entry);

						if (entry->weather_system.index != NONE)
						{
							visible[cluster->weather_palette_index] = true;

							if (cluster_index == camera_cluster_index)
							{
								distances[cluster->weather_palette_index] = -1.0f;
							}
							else
							{
								real minimum_distance = k_maximum_weather_distance;

								for (long j = 0; j < camera_cluster->portal_indices.count; j++)
								{
									short portal_index = *TAG_BLOCK_GET_ELEMENT(&camera_cluster->portal_indices, j, short);

									if (portal_index != NONE)
									{
										cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&bsp->cluster_portals, portal_index, cluster_portal);
										long count = portal->cluster_indices.get_count();
										bool found = false;

										for (long k = 0; k < count; k++)
										{
											if (portal->cluster_indices.get_elements()[k] == cluster_index)
											{
												found = true;
												break;
											}
										}

										if (found)
										{
											real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&bsp->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
											real distance = -plane3d_distance_to_point(plane, &global_window_parameters.camera.position);

											if (distance < 0.0f)
											{
												distance = -distance;
											}

											if (minimum_distance > distance)
											{
												minimum_distance = distance;
											}
										}
									}
								}

								if (distances[cluster->weather_palette_index] > minimum_distance)
								{
									distances[cluster->weather_palette_index] = minimum_distance;
								}
							}
						}
					}
				}

				for (long i = 0; i < k_maximum_visible_weather_systems; i++)
				{
					if (visible[i])
					{
						structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&bsp->weather_palette, i, structure_weather_palette_entry);

						if (entry->weather_system.index != NONE)
						{
							c_weather_system *weather_system = weather_system_definition_get(entry->weather_system.index);

							if (window_index == 0)
							{
								weather_system->get_wind_model()->update();
							}

							weather_system->update(m_elapsed_time_last_frame, true, true, distances[i]);
							weather_system->render(true, true);
						}
					}
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_weather);
}

void c_animated_background_plate::reset()
{
	for (long i = 0; i < k_background_plate_maximum_windows; i++)
	{
		csmemset(m_window_states[i].plate_centers, 0, sizeof(m_window_states[i].plate_centers));
		/* the size is that of the centers, so this clears what follows as well */
		csmemset(m_window_states[i].opacities, 0, sizeof(m_window_states[i].plate_centers));
		csmemset(m_window_states[i].plate_positions, 0, sizeof(m_window_states[i].plate_positions));
		csmemset(&m_window_states[i].camera_position, 0, sizeof(m_window_states[i].camera_position));
		m_window_states[i].opacity_scale = 1.0f;
		m_window_states[i].intensity = 1.0f;
		m_window_states[i].forward_position = 0.0f;
		m_window_states[i].maximum_speeds[0] = magnitude3d(&m_move_speeds[0]);
		m_window_states[i].maximum_speeds[1] = magnitude3d(&m_move_speeds[1]);
		m_window_states[i].maximum_speeds[2] = magnitude3d(&m_move_speeds[2]);
		m_window_states[i].wanders[0].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 307, -1.0f, 1.0f);
		m_window_states[i].wanders[0].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 308, -1.0f, 1.0f);
		m_window_states[i].wanders[0].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 309, -1.0f, 1.0f);
		m_window_states[i].wanders[1].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 310, -1.0f, 1.0f);
		m_window_states[i].wanders[1].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 311, -1.0f, 1.0f);
		m_window_states[i].wanders[1].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 312, -1.0f, 1.0f);
		m_window_states[i].wanders[2].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 313, -1.0f, 1.0f);
		m_window_states[i].wanders[2].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 314, -1.0f, 1.0f);
		m_window_states[i].wanders[2].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 315, -1.0f, 1.0f);
	}
}

bool c_animated_background_plate::destroy()
{
	return true;
}

bool c_animated_background_plate::update(real elapsed_time, c_weather_system *weather_system)
{
	long window_index = global_window_parameters.window_index;

	m_window_states[window_index].intensity = c_weather_scripting::get_weather_intensity();

	bool forward_motion = TEST_FLAG(m_flags, _background_plate_forward_motion_bit);
	bool auto_position_planes = TEST_FLAG(m_flags, _background_plate_auto_position_planes_bit);
	bool auto_scale_planes = TEST_FLAG(m_flags, _background_plate_auto_scale_planes_bit);

	real_point3d last_camera_point = m_window_states[window_index].camera_position;
	m_window_states[window_index].camera_position = global_window_parameters.camera.position;

	real_vector3d camera_displacement;
	camera_displacement.i = m_window_states[window_index].camera_position.x - last_camera_point.x;
	camera_displacement.j = m_window_states[window_index].camera_position.y - last_camera_point.y;
	camera_displacement.k = m_window_states[window_index].camera_position.z - last_camera_point.z;

	real distance_traveled = dot_product3d(&camera_displacement, &global_window_parameters.camera.forward);
	real plate_z_range = m_plate_z_far - m_plate_z_near;

	if (auto_position_planes)
	{
		m_plate_positions[0] = 0.25f;
		m_plate_positions[1] = 0.5f;
		m_plate_positions[2] = 0.75f;
	}

	if (forward_motion)
	{
		m_window_states[window_index].forward_position += distance_traveled / plate_z_range;
		m_window_states[window_index].forward_position -= (long)m_window_states[window_index].forward_position;
		if (m_window_states[window_index].forward_position < 0.0f)
		{
			m_window_states[window_index].forward_position = m_window_states[window_index].forward_position + 1.0f;
		}
	}

	for (long i = 0; i < k_background_plate_count; i++)
	{
		real plate_depth;

		if (forward_motion)
		{
			if (m_window_states[window_index].forward_position > m_plate_positions[i])
			{
				m_window_states[window_index].plate_positions[i] = 1.0f + m_plate_positions[i] - m_window_states[window_index].forward_position;
			}
			else
			{
				m_window_states[window_index].plate_positions[i] = m_plate_positions[i] - m_window_states[window_index].forward_position;
			}

			plate_depth = (m_window_states[window_index].plate_positions[i] * plate_z_range) + m_plate_z_near;
			m_window_states[window_index].opacities[i] = (1.0f - (m_window_states[window_index].plate_positions[i] * 2.0f - 1.0f) * (m_window_states[window_index].plate_positions[i] * 2.0f - 1.0f)) * m_opacities[i];
		}
		else
		{
			m_window_states[window_index].plate_positions[i] = m_plate_positions[i];
			plate_depth = m_window_states[window_index].plate_positions[i] * plate_z_range + m_plate_z_near;
			m_window_states[window_index].opacities[i] = m_opacities[i];
		}

		real tangent_half_fov = tanf(global_window_parameters.camera.vertical_field_of_view / 2.0f);
		real half_height = plate_depth * tangent_half_fov;
		real_point3d last_center = m_window_states[window_index].plate_centers[i];
		real_point3d view_position;
		real_vector3d wind_velocity;

		set_real_point3d(&view_position, 0.0f, 0.0f, -plate_depth);
		matrix4x3_transform_point(&global_window_parameters.projection.view_to_world, &view_position, &m_window_states[window_index].plate_centers[i]);

		weather_system->get_wind_model()->get_wind_velocity_at_point(&m_window_states[window_index].plate_centers[i], &m_window_states[window_index].wanders[i], &wind_velocity);
		wind_velocity.k -= weather_system->get_wind_model()->get_gravity_constant();

		if (m_masses[i] > k_real_epsilon)
		{
			wind_velocity.i /= m_masses[i];
			wind_velocity.j /= m_masses[i];
			wind_velocity.k /= m_masses[i];
		}

		m_move_speeds[i].i = m_move_speeds[i].i + wind_velocity.i;
		m_move_speeds[i].j = m_move_speeds[i].j + wind_velocity.j;
		m_move_speeds[i].k = m_move_speeds[i].k + wind_velocity.k;

		if (magnitude3d(&m_move_speeds[i]) > m_window_states[window_index].maximum_speeds[i])
		{
			normalize3d(&m_move_speeds[i]);
			scale_vector3d(&m_move_speeds[i], m_window_states[window_index].maximum_speeds[i], &m_move_speeds[i]);
		}

		if (auto_scale_planes)
		{
			m_window_states[window_index].texture_scales[i] = half_height * m_texture_scales[i];
		}
		else
		{
			m_window_states[window_index].texture_scales[i] = m_texture_scales[i];
		}

		real_point3d moved_center;
		real_point3d moved_center_in_view;
		real_point3d view_space_center;

		point_from_line3d(&last_center, &m_move_speeds[i], elapsed_time, &moved_center);
		matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &moved_center, &moved_center_in_view);
		matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &m_window_states[window_index].plate_centers[i], &view_space_center);
		moved_center_in_view.y = -moved_center_in_view.y;
		view_space_center.y = -view_space_center.y;

		m_window_states[window_index].texture_offsets[i].i += view_space_center.x - moved_center_in_view.x;
		m_window_states[window_index].texture_offsets[i].j += view_space_center.y - moved_center_in_view.y;
	}

	return true;
}

bool c_animated_background_plate::render()
{
	long window_index = global_window_parameters.window_index;
	long active_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
	long active_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
	real u_left = -1.0f;
	real u_right = 1.0f;
	real v_top = -1.0f;
	real v_bottom = 1.0f;
	s_background_plate_vertex screen_vertices[4];
	real_vector4d vertex_constants;

	screen_vertices[0].texcoord.x = 0.0f;
	screen_vertices[0].texcoord.y = 0.0f;
	screen_vertices[1].texcoord.x = (real)active_width;
	screen_vertices[1].texcoord.y = 0.0f;
	screen_vertices[2].texcoord.x = 0.0f;
	screen_vertices[2].texcoord.y = (real)active_height;
	screen_vertices[3].texcoord.x = (real)active_width;
	screen_vertices[3].texcoord.y = (real)active_height;

	screen_vertices[0].plate_texcoords[0].x = u_left * m_window_states[window_index].texture_scales[0];
	screen_vertices[0].plate_texcoords[0].y = v_top * m_window_states[window_index].texture_scales[0];
	screen_vertices[1].plate_texcoords[0].x = u_right * m_window_states[window_index].texture_scales[0];
	screen_vertices[1].plate_texcoords[0].y = v_top * m_window_states[window_index].texture_scales[0];
	screen_vertices[2].plate_texcoords[0].x = u_left * m_window_states[window_index].texture_scales[0];
	screen_vertices[2].plate_texcoords[0].y = v_bottom * m_window_states[window_index].texture_scales[0];
	screen_vertices[3].plate_texcoords[0].x = u_right * m_window_states[window_index].texture_scales[0];
	screen_vertices[3].plate_texcoords[0].y = v_bottom * m_window_states[window_index].texture_scales[0];

	screen_vertices[0].plate_texcoords[1].x = u_left * m_window_states[window_index].texture_scales[1];
	screen_vertices[0].plate_texcoords[1].y = v_top * m_window_states[window_index].texture_scales[1];
	screen_vertices[1].plate_texcoords[1].x = u_right * m_window_states[window_index].texture_scales[1];
	screen_vertices[1].plate_texcoords[1].y = v_top * m_window_states[window_index].texture_scales[1];
	screen_vertices[2].plate_texcoords[1].x = u_left * m_window_states[window_index].texture_scales[1];
	screen_vertices[2].plate_texcoords[1].y = v_bottom * m_window_states[window_index].texture_scales[1];
	screen_vertices[3].plate_texcoords[1].x = u_right * m_window_states[window_index].texture_scales[1];
	screen_vertices[3].plate_texcoords[1].y = v_bottom * m_window_states[window_index].texture_scales[1];

	screen_vertices[0].plate_texcoords[2].x = u_left * m_window_states[window_index].texture_scales[2];
	screen_vertices[0].plate_texcoords[2].y = v_top * m_window_states[window_index].texture_scales[2];
	screen_vertices[1].plate_texcoords[2].x = u_right * m_window_states[window_index].texture_scales[2];
	screen_vertices[1].plate_texcoords[2].y = v_top * m_window_states[window_index].texture_scales[2];
	screen_vertices[2].plate_texcoords[2].x = u_left * m_window_states[window_index].texture_scales[2];
	screen_vertices[2].plate_texcoords[2].y = v_bottom * m_window_states[window_index].texture_scales[2];
	screen_vertices[3].plate_texcoords[2].x = u_right * m_window_states[window_index].texture_scales[2];
	screen_vertices[3].plate_texcoords[2].y = v_bottom * m_window_states[window_index].texture_scales[2];

	for (long i = 0; i < k_background_plate_count; i++)
	{
		vertex_constants.i = m_window_states[window_index].texture_offsets[i].i * m_texture_scales[i];
		vertex_constants.j = m_window_states[window_index].texture_offsets[i].j * m_texture_scales[i];
		vertex_constants.k = 0.0f;
		vertex_constants.l = 0.0f;
		D3DDevice::SetVertexShaderConstant(i + k_background_plate_texture_offset_register, &vertex_constants, 1);
	}

	real_vector3d final_opacity;
	final_opacity.i = m_window_states[window_index].opacities[0] * m_window_states[window_index].intensity * m_window_states[window_index].opacity_scale;
	final_opacity.j = m_window_states[window_index].opacities[1] * m_window_states[window_index].intensity * m_window_states[window_index].opacity_scale;
	final_opacity.k = m_window_states[window_index].opacities[2] * m_window_states[window_index].intensity * m_window_states[window_index].opacity_scale;

	s_rasterizer_fog_plate_data plates_data;
	plates_data.enabled = true;
	plates_data.opacity_colors[0].red = 0.0f;
	plates_data.opacity_colors[0].green = PIN(final_opacity.i, 0.0f, 1.0f);
	plates_data.opacity_colors[0].blue = 0.0f;
	plates_data.opacity_colors[1].red = 0.0f;
	plates_data.opacity_colors[1].green = PIN(final_opacity.j, 0.0f, 1.0f);
	plates_data.opacity_colors[1].blue = 0.0f;
	plates_data.opacity_colors[2].red = 0.0f;
	plates_data.opacity_colors[2].green = PIN(final_opacity.k, 0.0f, 1.0f);
	plates_data.opacity_colors[2].blue = 0.0f;
	plates_data.tint_color.red = PIN(m_tint_colors[0].red, 0.0f, 1.0f);
	plates_data.tint_color.green = PIN(m_tint_colors[0].green, 0.0f, 1.0f);
	plates_data.tint_color.blue = PIN(m_tint_colors[0].blue, 0.0f, 1.0f);

	real plate_distance;
	bool should_render = rasterizer_fog_amazing_incredible_shit(&plates_data, m_depth_blend_z_near, m_depth_blend_z_far, _rasterizer_fog_mode_plates, false, false, true, true, &plate_distance);

	if (should_render)
	{
		real z = rasterizer_distance_to_z_value(plate_distance, _rasterizer_z_value_z_buffer);
		real w = rasterizer_distance_to_z_value(plate_distance, _rasterizer_z_value_w_buffer);
		real viewport_x = global_window_parameters.camera.viewport_bounds.x0;
		real viewport_y = global_window_parameters.camera.viewport_bounds.y0;

		rasterizer_shader_submit_initialize();
		set_real_vector4d(&screen_vertices[0].position, viewport_x - 0.5f, viewport_y - 0.5f, z, w);
		set_real_vector4d(&screen_vertices[1].position, active_width + viewport_x - 0.5f, viewport_y - 0.5f, z, w);
		set_real_vector4d(&screen_vertices[2].position, viewport_x - 0.5f, active_height + viewport_y - 0.5f, z, w);
		set_real_vector4d(&screen_vertices[3].position, active_width + viewport_x - 0.5f, active_height + viewport_y - 0.5f, z, w);

		bool const use_screen_shader = false;
		bool use_textures = true; /* never read */

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, 0x00FFFFFF);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, plate_distance > global_window_parameters.camera.z_near ? D3DZB_USEW : D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		if (use_screen_shader)
		{
			rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
			rasterizer_submit_stream_and_declaration_flush();
		}

		for (long stage = 1; stage <= k_background_plate_count; stage++)
		{
			rasterizer_set_texture_direct((short)stage, m_textures[stage - 1].index, 0, 0.0f);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXANISOTROPY, 0);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPMAPLODBIAS, 0);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXMIPLEVEL, 0);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_COLORSIGN, 0);
			rasterizer_submit_texture_stage_state(stage, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		}

		rasterizer_synchronize_textures_force_submit();
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_weather_plates, 0, 0);
		rasterizer_submit_stream_and_declaration_flush();

		D3DDevice::Begin(D3DPT_QUADSTRIP);

		D3DDevice::SetVertexData2f(1, screen_vertices[0].position.i, screen_vertices[0].position.j);
		D3DDevice::SetVertexData2f(2, screen_vertices[0].plate_texcoords[0].x, screen_vertices[0].plate_texcoords[0].y);
		D3DDevice::SetVertexData2f(3, screen_vertices[0].plate_texcoords[1].x, screen_vertices[0].plate_texcoords[1].y);
		D3DDevice::SetVertexData2f(4, screen_vertices[0].plate_texcoords[2].x, screen_vertices[0].plate_texcoords[2].y);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_vertices[0].position.i, screen_vertices[0].position.j, screen_vertices[0].position.k, screen_vertices[0].position.l);

		D3DDevice::SetVertexData2f(1, screen_vertices[1].position.i, screen_vertices[1].position.j);
		D3DDevice::SetVertexData2f(2, screen_vertices[1].plate_texcoords[0].x, screen_vertices[1].plate_texcoords[0].y);
		D3DDevice::SetVertexData2f(3, screen_vertices[1].plate_texcoords[1].x, screen_vertices[1].plate_texcoords[1].y);
		D3DDevice::SetVertexData2f(4, screen_vertices[1].plate_texcoords[2].x, screen_vertices[1].plate_texcoords[2].y);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_vertices[1].position.i, screen_vertices[1].position.j, screen_vertices[1].position.k, screen_vertices[1].position.l);

		D3DDevice::SetVertexData2f(1, screen_vertices[2].position.i, screen_vertices[2].position.j);
		D3DDevice::SetVertexData2f(2, screen_vertices[2].plate_texcoords[0].x, screen_vertices[2].plate_texcoords[0].y);
		D3DDevice::SetVertexData2f(3, screen_vertices[2].plate_texcoords[1].x, screen_vertices[2].plate_texcoords[1].y);
		D3DDevice::SetVertexData2f(4, screen_vertices[2].plate_texcoords[2].x, screen_vertices[2].plate_texcoords[2].y);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_vertices[2].position.i, screen_vertices[2].position.j, screen_vertices[2].position.k, screen_vertices[2].position.l);

		D3DDevice::SetVertexData2f(1, screen_vertices[3].position.i, screen_vertices[3].position.j);
		D3DDevice::SetVertexData2f(2, screen_vertices[3].plate_texcoords[0].x, screen_vertices[3].plate_texcoords[0].y);
		D3DDevice::SetVertexData2f(3, screen_vertices[3].plate_texcoords[1].x, screen_vertices[3].plate_texcoords[1].y);
		D3DDevice::SetVertexData2f(4, screen_vertices[3].plate_texcoords[2].x, screen_vertices[3].plate_texcoords[2].y);
		D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, screen_vertices[3].position.i, screen_vertices[3].position.j, screen_vertices[3].position.k, screen_vertices[3].position.l);

		D3DDevice::End();

		D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
		D3DDevice::SetPixelShader(0);
	}

	return true;
}

/* Splits a depth into the two bytes that a pixel shader can read, and returns what they stand for. */
real c_animated_background_plate::quantized_depth(real depth, real *high, real *low)
{
	real scaled_depth = depth * 65536.0f;
	unsigned long integer_depth = (unsigned long)scaled_depth;

	*high = (integer_depth >> 8) * (1.0f / 255.0f);
	*low = (integer_depth & 0xFF) * (1.0f / 255.0f);

	return integer_depth / 65536.0f;
}

void c_animated_background_plate::caculate_depth_mappping(real depth0, real depth1, real *bias_high, real *scale_high, real *bias_low, real *scale_low)
{
	if (depth0 < 0.0f)
	{
		depth0 = 0.0f;
	}
	if (depth0 > 1.0f)
	{
		depth0 = 1.0f;
	}
	if (depth1 < 0.0f)
	{
		depth1 = 0.0f;
	}
	if (depth1 > 1.0f)
	{
		depth1 = 1.0f;
	}

	if (depth0 > depth1)
	{
		real temp = depth1;
		depth1 = depth0;
		depth0 = temp;
	}

	real high_bits_d0;
	real low_bits_d0;
	real high_bits_d1;
	real low_bits_d1;
	real quantized_depth0 = quantized_depth(depth0, &high_bits_d0, &low_bits_d0);
	real quantized_depth1 = quantized_depth(depth1, &high_bits_d1, &low_bits_d1);
	real z_scale = 1.0f / (quantized_depth1 - quantized_depth0);

	if (z_scale > 16.0f)
	{
		z_scale = 16.0f;
		depth0 = (depth0 + depth1) * 0.5f - 0.5f / z_scale;
		depth1 = depth0 + 1.0f / z_scale;

		quantized_depth0 = quantized_depth(depth0, &high_bits_d0, &low_bits_d0);
		quantized_depth1 = quantized_depth(depth1, &high_bits_d1, &low_bits_d1);
	}

	*bias_high = high_bits_d0;
	*scale_high = z_scale / 16.0f;
	*scale_low = z_scale * (1.0f / 255.0f);
	*bias_low = low_bits_d0;
}

bool c_animated_background_plate::set_pixel_shader()
{
	D3DPIXELSHADERDEF psd;

	csmemset(&psd, 0, sizeof(psd));
	psd.PSCombinerCount = PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	psd.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
	psd.PSInputTexture = PS_INPUTTEXTURE(0, 0, 0, 0);
	psd.PSDotMapping = PS_DOTMAPPING(0, 0, 0, 0);
	psd.PSCompareMode = PS_COMPAREMODE(0, 0, 0, 0);

	psd.PSRGBInputs[0] = PS_COMBINERINPUTS(
		PS_REGISTER_T0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_ONE,
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_NEGATIVE_ONE);
	psd.PSAlphaInputs[0] = PS_COMBINERINPUTS(
		PS_REGISTER_T0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA,
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[0] = 0;
	psd.PSConstant1[0] = 0;

	psd.PSRGBInputs[1] = PS_COMBINERINPUTS(
		PS_REGISTER_T1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_T2 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA);
	psd.PSAlphaInputs[1] = PS_COMBINERINPUTS(
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T1, PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
	psd.PSConstant0[1] = 0xFF0000FF;
	psd.PSConstant1[1] = 0x80000080;

	psd.PSRGBInputs[2] = PS_COMBINERINPUTS(
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_ONE,
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA);
	psd.PSAlphaInputs[2] = PS_COMBINERINPUTS(
		PS_REGISTER_T3 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
	psd.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[2] = 0;
	psd.PSConstant1[2] = 0x80000000;

	psd.PSRGBInputs[3] = PS_COMBINERINPUTS(
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_ONE,
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY);
	psd.PSAlphaInputs[3] = PS_COMBINERINPUTS(
		PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT,
		PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[3] = 0x000000FF;
	psd.PSConstant1[3] = 0;

	psd.PSRGBInputs[4] = PS_COMBINERINPUTS(
		PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA,
		PS_REGISTER_T0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	psd.PSAlphaInputs[4] = PS_COMBINERINPUTS(
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA,
		PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[4] = 0x7FFFFFFF;
	psd.PSConstant1[4] = 0;

	psd.PSRGBInputs[5] = PS_COMBINERINPUTS(
		PS_REGISTER_ONE,
		PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	psd.PSAlphaInputs[5] = PS_COMBINERINPUTS(
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);
	psd.PSConstant0[5] = 0;
	psd.PSConstant1[5] = 0;

	psd.PSRGBInputs[6] = PS_COMBINERINPUTS(
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	psd.PSAlphaInputs[6] = PS_COMBINERINPUTS(
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA,
		PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[6] = 0;
	psd.PSConstant1[6] = 0;

	psd.PSRGBInputs[7] = PS_COMBINERINPUTS(
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	psd.PSAlphaInputs[7] = PS_COMBINERINPUTS(
		PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
		PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
	psd.PSRGBOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	psd.PSConstant0[7] = 0;
	psd.PSConstant1[7] = 0;

	psd.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(
		PS_REGISTER_T1,
		PS_REGISTER_R1 | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO);
	psd.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(
		PS_REGISTER_ZERO,
		PS_REGISTER_ZERO,
		PS_REGISTER_R1 | PS_CHANNEL_ALPHA,
		PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NORMAL);
	psd.PSFinalCombinerConstant0 = 0;
	psd.PSFinalCombinerConstant1 = 0;
	psd.PSC0Mapping = 0;
	psd.PSC1Mapping = 0;
	psd.PSFinalCombinerConstants = PS_FINALCOMBINERCONSTANTS(0xF, 0xF, PS_GLOBALFLAGS_TEXMODE_ADJUST);

	HRESULT result = D3DDevice::SetPixelShaderProgram(&psd);

	if (FAILED(result))
	{
		return false;
	}

	return true;
}

bool c_particle_system_lite::destroy()
{
	geometry_cache_block_delete(&m_block_info);

	return true;
}

static bool point_in_polyhydron(structure_weather_polyhedron *polyhedron, real_point3d const *point)
{
	bool result = false;

	if (distance_squared3d(&polyhedron->bounding_sphere_center, point) < polyhedron->bounding_sphere_radius * polyhedron->bounding_sphere_radius)
	{
		bool outside = false;

		for (long plane_index = 0; plane_index < polyhedron->planes.count; plane_index++)
		{
			real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&polyhedron->planes, plane_index, real_plane3d);

			if (plane3d_distance_to_point(plane, point) > k_real_epsilon)
			{
				outside = true;
				break;
			}
		}

		result = !outside;
	}

	return result;
}

bool c_particle_system_lite::update(c_weather_system *weather_system, real distance)
{
	real fade = 1.0f;
	real_vector4d view_box = *(real_vector4d *)&m_view_box_width;
	real_point3d camera_position = global_window_parameters.camera.position;
	structure_weather_polyhedron *weather_polyhedra[MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE];
	long polyhedron_count = 0;

	profile_enter(weather_particle_system_update);

	if (distance > 0.0f)
	{
		if (weather_system->get_fade_radius() > 0.0f)
		{
			fade = 1.0f - MIN(1.0f, distance / weather_system->get_fade_radius());
		}
		else
		{
			fade = 0.0f;
		}
	}

	m_time = m_time + c_weather_renderer::m_elapsed_time_last_frame;

	if (geometry_cache_block_load(&m_block_info))
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);
		long player_count = PIN(players_user_active_count(), 1, k_number_of_users);
		long window_particle_count = data->particles.count / player_count;
		long window_index = global_window_parameters.window_index;
		long first_particle = window_particle_count * window_index;
		long target_count = (long)(c_weather_scripting::get_weather_intensity() * window_particle_count);
		structure_bsp *bsp = global_structure_bsp_get();
		real maximum_box_dimension = MAX(MAX(m_view_box_width, m_view_box_height), m_view_box_depth);

		if (bsp->weather_polyhedra.count > 0)
		{
			for (long polyhedron_index = 0; polyhedron_index < bsp->weather_polyhedra.count; polyhedron_index++)
			{
				structure_weather_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&bsp->weather_polyhedra, polyhedron_index, structure_weather_polyhedron);

				if (distance_squared3d(&global_window_parameters.camera.position, &polyhedron->bounding_sphere_center) < SQR(maximum_box_dimension + polyhedron->bounding_sphere_radius))
				{
					weather_polyhedra[polyhedron_count++] = polyhedron;
				}
			}
		}

		long active_count = 0;
		for (long particle_index = first_particle; particle_index < first_particle + window_particle_count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			if (particle_state->creation_time >= 0.0f)
			{
				particle_state->creation_time += c_weather_renderer::m_elapsed_time_last_frame;

				c_wind_model *wind_model = weather_system->get_wind_model();
				real_vector3d wind;
				real_vector3d acceleration;

				wind_model->get_wind_velocity_at_point(&particle->position, &particle_state->wander, &wind);

				if (particle_state->mass > k_real_epsilon)
				{
					acceleration.i = wind.i / particle_state->mass;
					acceleration.j = wind.j / particle_state->mass;
					acceleration.k = wind.k / particle_state->mass;
				}
				else
				{
					particle_state->mass = f_random_01() * 0.7f + 0.1f;
					acceleration.i = wind.i / particle_state->mass;
					acceleration.j = wind.j / particle_state->mass;
					acceleration.k = wind.k / particle_state->mass;
				}
				acceleration.k -= weather_system->get_wind_model()->get_gravity_constant();

				real elapsed_time = c_weather_renderer::m_elapsed_time_last_frame;
				particle_state->velocity.i = particle_state->velocity.i + (acceleration.i * elapsed_time);
				particle_state->velocity.j = acceleration.j * elapsed_time + particle_state->velocity.j;
				particle_state->velocity.k = acceleration.k * elapsed_time + particle_state->velocity.k;

				real velocity_magnitude_squared = magnitude_squared3d(&particle_state->velocity);
				if (velocity_magnitude_squared > SQR(m_maximum_velocity) && velocity_magnitude_squared > SQR(_real_epsilon))
				{
					real velocity_scale = approximate_reciprocal_square_root(velocity_magnitude_squared) * m_maximum_velocity;
					scale_vector3d(&particle_state->velocity, velocity_scale, &particle_state->velocity);
				}

				particle->position.x = (particle_state->velocity.i * elapsed_time) + particle->position.x;
				particle->position.y = particle_state->velocity.j * elapsed_time + particle->position.y;
				particle->position.z = particle_state->velocity.k * elapsed_time + particle->position.z;

				real_point3d view_position;
				matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &particle->position, &view_position);

				if (view_box.i > k_real_epsilon && view_box.j > k_real_epsilon && view_box.k > k_real_epsilon)
				{
					view_position.x /= view_box.i;
					view_position.x = view_position.x - (long)view_position.x;

					bool wrapped = false;
					if (view_position.x < -0.5f)
					{
						view_position.x = view_position.x + 1.0f;
						wrapped = true;
					}
					else if (view_position.x > 0.5f)
					{
						view_position.x = (view_position.x - 1.0f);
						wrapped = true;
					}
					view_position.x *= view_box.i;

					view_position.y /= view_box.j;
					view_position.y = view_position.y - (long)view_position.y;
					if (view_position.y < -0.5f)
					{
						view_position.y = view_position.y + 1.0f;
						wrapped = true;
					}
					else if (view_position.y > 0.5f)
					{
						view_position.y = view_position.y - 1.0f;
						wrapped = true;
					}
					view_position.y *= view_box.j;

					if (view_position.z < -view_box.k)
					{
						wrapped = true;
					}
					view_position.z /= view_box.k;
					view_position.z = view_position.z - (long)view_position.z;
					if (view_position.z > 0.0f)
					{
						view_position.z = view_position.z - 1.0f;
						wrapped = true;
					}
					view_position.z *= view_box.k;

					if (!wrapped)
					{
						if (m_type != _weather_particle_type_rain)
						{
							real distance_squared = magnitude_squared3d((real_vector3d *)&view_position);
							if (distance_squared < k_particle_fade_distance_squared)
							{
								unsigned long alpha = (unsigned long)((real)(distance_squared * (1.0f / k_particle_fade_distance_squared)) * fade * 256.0f);
								particle->color = (alpha << 24) | 0x00FFFFFF;
							}
						}
					}
					else
					{
						matrix4x3_transform_point(&global_window_parameters.projection.view_to_world, &view_position, &particle->position);
					}
				}

				bool culled = false;
				real exclusion_distance = m_exclusion_radius;
				if (exclusion_distance > 0.0f && distance_squared3d(&particle->position, &global_window_parameters.camera.position) < SQR(exclusion_distance))
				{
					culled = true;
				}

				if (!culled)
				{
					for (long polyhedron_index = 0; polyhedron_index < polyhedron_count; polyhedron_index++)
					{
						if (point_in_polyhydron(weather_polyhedra[polyhedron_index], &particle->position))
						{
							culled = true;
							break;
						}
					}
				}

				if (active_count > target_count || culled)
				{
					particle_state->creation_time = -1.0f;
				}
				else
				{
					active_count++;
				}
			}
			else if (active_count < target_count)
			{
				/* an original bug: active_count does not count the new particles, so all free ones are born at once and the surplus dies in the next frame */
				particle->color = 0xFFFFFFFF;
				particle_state->mass = (m_maximum_mass - m_minimum_mass) * f_random_01() + m_minimum_mass;
				particle_state->velocity.i = f_random_01() * m_initial_velocity.i;
				particle_state->velocity.j = f_random_01() * m_initial_velocity.j;
				particle_state->velocity.k = f_random_01() * m_initial_velocity.k;
				particle->size = f_random_01() * (m_maximum_size - m_minimum_size) + m_minimum_size;
				particle_state->creation_time = 0.0f;
				particle->position.x = f_random_minus1_to_1() * view_box.k + camera_position.x;
				particle->position.y = f_random_minus1_to_1() * view_box.i + camera_position.y;
				particle->position.z = f_random_minus1_to_1() * view_box.j + camera_position.z;
				particle_state->wander.i = f_random_minus1_to_1();
				particle_state->wander.j = f_random_minus1_to_1();
				particle_state->wander.k = f_random_minus1_to_1();
			}
		}
	}

	profile_exit(weather_particle_system_update);

	return true;
}

bool c_particle_system_lite::render()
{
	rasterizer_profile_begin(_rasterizer_profile_weather_particles);
	rasterizer_profile_insert_section_begin("weather particles", NULL);

	bool success = true;
	bool is_rain = m_type == _weather_particle_type_rain;

	if (geometry_cache_block_load(&m_block_info))
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		rasterizer_shader_submit_initialize();
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_weather_particles, 0, 0);
		rasterizer_setup_windows_vertex_shader_constants(false, global_window_parameters.camera, global_window_parameters.projection, global_rasterizer_state.rasterizer_target);
		success = set_pixel_shader(is_rain);

		if (!is_rain)
		{
			D3DDevice::SetRenderState(D3DRS_POINTSPRITEENABLE, TRUE);
			D3DDevice::SetRenderState(D3DRS_POINTSCALEENABLE, TRUE);
			D3DDevice::SetRenderState(D3DRS_POINTSCALE_A, FtoDW(0.0f));
			D3DDevice::SetRenderState(D3DRS_POINTSCALE_B, FtoDW(0.0f));
			D3DDevice::SetRenderState(D3DRS_POINTSCALE_C, FtoDW(1.0f));
		}

		unsigned long minimum_alpha = (long)(m_minimum_opacity * 256.0f) << 24;
		unsigned long maximum_alpha = (long)(m_maximum_opacity * 256.0f) << 24;

		D3DDevice::SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		D3DDevice::SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		D3DDevice::SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
		D3DDevice::SetRenderState(D3DRS_ALPHAREF, 0);
		D3DDevice::SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
		D3DDevice::SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
		D3DDevice::SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

		if (!is_rain)
		{
			rasterizer_set_texture_direct(3, m_sprites_bitmap.index, 0, 0.0f);
		}
		rasterizer_synchronize_textures_force_submit();

		if (m_type != _weather_particle_type_rain)
		{
			D3DDevice::Begin(D3DPT_POINTLIST);
		}
		else
		{
			D3DDevice::SetRenderState(D3DRS_LINEWIDTH, FtoDW(m_rain_line_width));
			D3DDevice::Begin(D3DPT_LINELIST);
		}

		long player_count = PIN(players_user_active_count(), 1, k_number_of_users);
		long window_particle_count = data->particles.count / player_count;
		long window_index = global_window_parameters.window_index;
		long first_particle = window_particle_count * window_index;

		for (long particle_index = first_particle; particle_index < first_particle + window_particle_count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			if (particle_state->creation_time > 0.0f)
			{
				if (!is_rain)
				{
					D3DDevice::SetVertexDataColor(_weather_vertex_color_register, particle->color);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, particle->position.x, particle->position.y, particle->position.z, particle->size * 16777215.0f);
				}
				else
				{
					real_point3d tail;

					tail.x = particle->position.x - m_rain_streak_scale * particle_state->velocity.i * c_weather_renderer::m_elapsed_time_last_frame;
					tail.y = particle->position.y - m_rain_streak_scale * particle_state->velocity.j * c_weather_renderer::m_elapsed_time_last_frame;
					tail.z = particle->position.z - m_rain_streak_scale * particle_state->velocity.k * c_weather_renderer::m_elapsed_time_last_frame;

					D3DDevice::SetVertexDataColor(_weather_vertex_color_register, (particle->color & 0x00FFFFFF) | minimum_alpha);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, tail.x, tail.y, tail.z, 1.0f);
					D3DDevice::SetVertexDataColor(_weather_vertex_color_register, (particle->color & 0x00FFFFFF) | maximum_alpha);
					D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, particle->position.x, particle->position.y, particle->position.z, 1.0f);
				}
			}
		}

		D3DDevice::End();

		D3DDevice::SetRenderState(D3DRS_POINTSPRITEENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_POINTSCALEENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_shader_submit_initialize();
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_weather_particles);

	return success;
}

bool c_particle_system_lite::set_pixel_shader(bool rain)
{
	D3DPIXELSHADERDEF psd;
	csmemset(&psd, 0, sizeof(psd));

	psd.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	psd.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, rain ? PS_TEXTUREMODES_NONE : PS_TEXTUREMODES_PROJECT2D);
	psd.PSInputTexture = 0;
	psd.PSDotMapping = 0;
	psd.PSCompareMode = 0;

	if (!rain)
	{
		/* r0 = v0 * t3 */
		psd.PSRGBInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_RGB,
			PS_REGISTER_T3 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_RGB,
			PS_REGISTER_ZERO,
			PS_REGISTER_ZERO);
		psd.PSAlphaInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
			PS_REGISTER_T3 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
		psd.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		psd.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		psd.PSConstant0[0] = 0;
		psd.PSConstant1[0] = 0;
	}
	else
	{
		/* r0 = v0 */
		psd.PSRGBInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_RGB,
			PS_REGISTER_ONE,
			PS_REGISTER_ZERO,
			PS_REGISTER_ZERO);
		psd.PSAlphaInputs[0] = PS_COMBINERINPUTS(
			PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA,
			PS_REGISTER_ONE | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO | PS_CHANNEL_ALPHA);
		psd.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		psd.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		psd.PSConstant0[0] = 0;
		psd.PSConstant1[0] = 0;
	}

	psd.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	psd.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_FINALCOMBINERSETTING_CLAMP_SUM);
	psd.PSFinalCombinerConstant0 = 0;
	psd.PSFinalCombinerConstant1 = 0;
	psd.PSC0Mapping = 0xFFFFFFFF;
	psd.PSC1Mapping = 0xFFFFFFFF;
	psd.PSFinalCombinerConstants = PS_FINALCOMBINERCONSTANTS(0xF, 0xF, PS_GLOBALFLAGS_TEXMODE_ADJUST);

	HRESULT result = D3DDevice::SetPixelShaderProgram(&psd);
	if (FAILED(result))
	{
		return false;
	}

	return true;
}

void c_weather_system::reset()
{
	for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
	{
		c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

		plate->reset();
	}

	for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
	{
		c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

		particle_system->initialize();
	}

	m_wind_model.initialize();
}

bool c_weather_system::update(real elapsed_time, bool update_particles, bool update_background_plates, real distance)
{
	bool success = true;

	if (update_background_plates)
	{
		for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
		{
			c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

			success = success && plate->update(elapsed_time, this);
		}
	}

	if (update_particles)
	{
		for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

			success = success && particle_system->update(this, distance);
		}
	}

	return success;
}

bool c_weather_system::render(bool render_particles, bool render_background_plates)
{
	bool success = true;

	if (render_background_plates)
	{
		for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
		{
			c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

			success = success && plate->render();
		}
	}

	if (render_particles)
	{
		for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

			success = success && particle_system->render();
		}
	}

	return success;
}

bool c_weather_system::destroy()
{
	return true;
}

void c_weather_scripting::initialize()
{
	m_current_state = _weather_state_on;
	m_current_intensity = 1.0f;
	m_target_intensity = 1.0f;
	m_current_action = _weather_scripting_action_none;
	m_intensity_incr = 0.0f;
}

#else

/* The other platforms do not draw the weather. */

void c_animated_background_plate::reset()
{
}

bool c_animated_background_plate::destroy()
{
	return true;
}

bool c_animated_background_plate::update(real elapsed_time, c_weather_system *weather_system)
{
	return true;
}

bool c_animated_background_plate::render()
{
	return true;
}

bool c_particle_system_lite::destroy()
{
	return true;
}

bool c_particle_system_lite::update(c_weather_system *weather_system, real distance)
{
	return true;
}

bool c_particle_system_lite::render()
{
	return true;
}

void c_weather_system::reset()
{
}

bool c_weather_system::update(real elapsed_time, bool update_particles, bool update_background_plates, real distance)
{
	return true;
}

bool c_weather_system::render(bool render_particles, bool render_background_plates)
{
	return true;
}

bool c_weather_system::destroy()
{
	return true;
}

void c_weather_renderer::render_weather()
{
}

void c_weather_renderer::initialize()
{
}

#endif

bool c_particle_system_lite::initialize()
{
	m_time = 0.0f;
	m_initialized = false;

	if (m_particle_system_data.count > 0)
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		for (long particle_index = 0; particle_index < data->particles.count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			particle->color = 0xFFFFFFFF;

			if ((m_minimum_mass < k_real_epsilon && m_maximum_mass < k_real_epsilon) || m_minimum_mass > m_maximum_mass)
			{
				m_minimum_mass = 0.1f;
				m_maximum_mass = 0.8f;
			}

			particle_state->mass = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1939, m_minimum_mass, m_maximum_mass);
			particle_state->velocity.i = f_random_01() * m_initial_velocity.i;
			particle_state->velocity.j = f_random_01() * m_initial_velocity.j;
			particle_state->velocity.k = (f_random_01() * m_initial_velocity.k);
			normalize3d(&particle_state->velocity);
			particle->size = f_random_01() * (m_maximum_size - m_minimum_size) + m_minimum_size;
			particle_state->creation_time = 0.0f;

			if (m_view_box_width < k_real_epsilon)
			{
				m_view_box_width = 1.0f;
			}
			if (m_view_box_height < k_real_epsilon)
			{
				m_view_box_height = 1.0f;
			}
			if (m_view_box_depth < k_real_epsilon)
			{
				m_view_box_depth = 1.0f;
			}

			particle->position.x = f_random_minus1_to_1() * m_view_box_depth;
			particle->position.y = f_random_minus1_to_1() * m_view_box_width;
			particle->position.z = f_random_minus1_to_1() * m_view_box_height;
			particle_state->wander.i = f_random_minus1_to_1();
			particle_state->wander.j = f_random_minus1_to_1();
			particle_state->wander.k = (f_random_minus1_to_1());
		}

		m_initialized = true;
	}

	m_intensity = 1.0f;

	return true;
}

#ifdef _XBOX

/* The render states take the bits of a real. */
static unsigned long FtoDW(real value)
{
	return *(unsigned long *)&value;
}

#endif
