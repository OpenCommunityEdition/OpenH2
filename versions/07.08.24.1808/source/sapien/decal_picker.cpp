/* ---------- headers */

#include "stdafx.h"
#include "sapien/decal_picker.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "physics/collisions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render_debug.h"
#include "render/render_cameras.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/create_tool_interface.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/create_tool_old_markers.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/scenario_object_collection_helper.h"
#include "sapien/simple_move_tasks.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\decal_picker.cpp"

#define DECAL_TEST_DISTANCE 0.1f

enum
{
	k_decal_vertex_count = 4
};

/* ---------- structures */

struct decal_editor_vertex
{
	real_point3d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- prototypes */

void decal_get_object_sphere(scenario_decal const &decal, real_point3d *position, real *radius);

/* ---------- classes */

class decal_move_task : public create_tool_default_move_task
{
public:
	decal_move_task(scenario_object_collection &collection) :
		m_collection(collection)
	{
	}

	/* the name is that of the same function of the tasks for lights */
	virtual bool dispose(create_tool_interface *tool, point2d const &point)
	{
		return true;
	}

protected:
	scenario_object_collection &m_collection;
};

class decal_rotate_task : public decal_move_task
{
public:
	decal_rotate_task(scenario_object_collection &collection) :
		decal_move_task(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		long decal_index = tool->get_focus_index();
		scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(decal_index, &scenario_decals_block);

		m_angle = 0.0f;
		if (get_decal_forward_up(*decal, &m_forward, &m_up))
		{
			(&m_task)->set_angle(decal->position, m_up, 0.0f);
			(&m_task)->initialize(point);
		}
	}

	virtual void move_to(create_tool_interface *tool, point2d const &point)
	{
		real_vector3d dummy_axis;
		real new_angle;

		(&m_task)->move_to(point);
		(&m_task)->get_angle(&dummy_axis, &new_angle);

		real angle_change = new_angle - m_angle;

		m_angle = new_angle;
		rotate_vector_about_axis(&m_forward, &m_up, sine(angle_change), cosine(angle_change));

		long decal_index = tool->get_focus_index();
		scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(decal_index, &scenario_decals_block);

		set_decal_forward_up(decal, m_forward, m_up);
		editor_set_modified(NONE, true);
	}

private:
	simple_rotate_angle_task m_task;
	real m_angle;
	real_vector3d m_up;
	real_vector3d m_forward;
};

class scenario_decal_placement_helper : public scenario_object_collection_helper
{
public:
	virtual bool get_position(tag_block_interface *block, void const *element, real_point3d *position) const
	{
		*position = ((scenario_decal const *)element)->position;

		return true;
	}

	virtual void get_orientation(tag_block_interface *block, void const *element, game_object_orientation *orientation) const
	{
		scenario_decal const *decal = (scenario_decal const *)element;

		get_decal_forward_up(*decal, &orientation->forward, &orientation->up);
	}

	virtual void set_position(tag_block_interface *block, void *element, real_point3d const &position)
	{
		((scenario_decal *)element)->position = position;
	}

	virtual void set_orientation(tag_block_interface *block, void *element, game_object_orientation const &orientation)
	{
		set_decal_forward_up((scenario_decal *)element, orientation.forward, orientation.up);
	}

	virtual unsigned long get_movement_flags(tag_block_interface *block, void const *element) const
	{
		return 0x11;
	}

	virtual bool force_local_axes(tag_block_interface *block) const
	{
		return true;
	}

	virtual bool is_valid(tag_block_interface *block, void const *element, game_view_interface *game_view) const
	{
		real_point3d position;

		get_position(block, element, &position);

		return game_view->cluster_index_from_point(position) != NONE;
	}
};

class scenario_decal_attribute_picker
{
public:
	virtual bool hit_test(scenario_decal const &decal, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point) = 0;
};

static inline real decal_get_object_radius(scenario_decal const &decal)
{
	real radius;
	real_point3d position;

	decal_get_object_sphere(decal, &position, &radius);

	return radius;
}

class scenario_decal_position_picker : public scenario_decal_attribute_picker
{
public:
	virtual bool hit_test(scenario_decal const &decal, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		bool hit = false;
		real radius = editor_get_world_size(decal.position, decal_get_object_radius(decal) * marker_config.axis_handle_size / marker_config.axis_length, marker_config.center_handle_size) * marker_config.hit_test_scale;
		real t = fast_vector_intersection_with_sphere(&origin, &direction, &decal.position, radius);

		hit = IN_RANGE(t, 0.0f, 1.05f);
		if (hit)
		{
			point_from_line3d(&origin, &direction, t, hit_point);
		}

		return hit;
	}
};

class scenario_decal_rotate_picker : public scenario_decal_attribute_picker
{
public:
	virtual bool hit_test(scenario_decal const &decal, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point)
	{
		bool hit = false;
		real_vector3d forward;
		real_vector3d up;

		if (get_decal_forward_up(decal, &forward, &up))
		{
			real_point3d test_point;

			point_from_line3d(&decal.position, &forward, editor_get_world_size(decal.position, decal_get_object_radius(decal), marker_config.axis_length), &test_point);

			real radius = editor_get_world_size(decal.position, decal_get_object_radius(decal) * marker_config.axis_handle_size / marker_config.axis_length, marker_config.axis_handle_size) * marker_config.hit_test_scale;
			real t = fast_vector_intersection_with_sphere(&origin, &direction, &test_point, radius);

			hit = IN_RANGE(t, 0.0f, 1.05f);
			if (hit)
			{
				point_from_line3d(&origin, &direction, t, hit_point);
			}
		}

		return hit;
	}
};

class decal_move_position_task : public decal_move_task
{
public:
	decal_move_position_task(scenario_object_collection &collection) :
		decal_move_task(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point)
	{
		long decal_index = tool->get_focus_index();
		scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(decal_index, &scenario_decals_block);

		m_initial_decal = *decal;

		(&m_task)->set_position(decal->position);
		(&m_task)->initialize(point);
	}

	virtual void move_to(create_tool_interface *tool, point2d const &point)
	{
		(&m_task)->move_to(point);

		long decal_index = tool->get_focus_index();
		scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(decal_index, &scenario_decals_block);
		scenario_decal current_decal = m_initial_decal;
		real_point3d new_position;
		s_editor_collision_result result;

		(&m_task)->get_position(&new_position);
		(&m_task)->get_collision_point(&result);
		if (set_decal_from_collision(&current_decal, result))
		{
			*decal = current_decal;
		}

		editor_set_modified(NONE, true);
	}

private:
	simple_free_move_task m_task;
	scenario_decal m_initial_decal;
};

/* ---------- globals */

boost::shared_ptr<scenario_object_collection_helper> scenario_decal_helper(new scenario_decal_placement_helper);

/* ---------- code */

bool get_decal_forward_up(scenario_decal const &decal, real_vector3d *forward, real_vector3d *up)
{
	s_editor_collision_result collision;
	real_point3d position = decal.position;
	real_euler_angles2d angles;
	real_vector3d direction;

	angles.yaw = decal.yaw * DECAL_YAW_SCALE;
	angles.pitch = decal.pitch * DECAL_PITCH_SCALE;
	vector3d_from_euler_angles2d(&direction, &angles);
	point_from_line3d(&position, &direction, -DECAL_TEST_DISTANCE, &position);

	bool success = editor_collision_test_vector(&position, &direction, 0, NONE, &collision) != false;

	if (success)
	{
		*up = collision.plane.n;

		real dot_product = dot_product3d(up, &direction);

		if (dot_product < 0.9f)
		{
			real_vector3d right;

			scale_vector3d(up, -dot_product, forward);
			add_vectors3d(&direction, forward, forward);
			normalize3d(forward);
			cross_product3d(up, cross_product3d(forward, up, &right), forward);
			normalize3d(forward);
		}
	}

	return success;
}

void set_decal_forward_up(scenario_decal *decal, real_vector3d const &forward, real_vector3d const &up)
{
	if (valid_real_vector3d_axes2(&forward, &up))
	{
		real_euler_angles2d angles;
		real_vector3d direction;

		subtract_vectors3d(&forward, &up, &direction);
		normalize3d(&direction);
		euler_angles2d_from_vector3d(&angles, &direction);
		decal->yaw = (char)PIN(angles.yaw * (1.0f / DECAL_YAW_SCALE), -127, 127);
		decal->pitch = (char)PIN(angles.pitch * (1.0f / DECAL_PITCH_SCALE), -127, 127);
	}
}

bool set_decal_from_collision(scenario_decal *decal, s_editor_collision_result const &collision)
{
	if (collision.type != NONE)
	{
		real_vector3d reference_normal;
		real_vector3d dummy_forward;
		real_quaternion q;

		get_decal_forward_up(*decal, &dummy_forward, &reference_normal);

		if (normalize3d(&reference_normal) != 0.0f)
		{
			quaternion_from_unit_vectors(&q, &reference_normal, &collision.plane.n);
		}
		else
		{
			q.v = *global_zero_vector3d;
			q.w = 1.0f;
		}

		real_vector3d new_forward;
		real_vector3d dummy_up;

		get_decal_forward_up(*decal, &new_forward, &dummy_up);
		quaternion_transform_point(&q, (real_point3d const *)&new_forward, (real_point3d *)&new_forward);
		set_decal_forward_up(decal, new_forward, collision.plane.n);
		decal->position = collision.point;
	}

	return collision.type != NONE;
}

void decal_get_object_sphere(scenario_decal const &decal, real_point3d *position, real *radius)
{
	match_line_base(135);

	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	*position = decal.position;

	scenario_block_interface<scenario_decal_palette_entry> palette(global_scenario_get()->decal_palette);

	if (PIN(decal.palette_index, 0, palette.size() - 1) == decal.palette_index && palette[decal.palette_index].reference.index != NONE)
	{
		decal_definition const *definition = (decal_definition const *)tag_get(DECAL_DEFINITION_TAG, palette[decal.palette_index].reference.index);

		*radius = (definition->radius_lower_bounds + definition->radius_upper_bounds) / 2.0f;
	}
	else
	{
		*radius = 1.0f;
	}
}

scenario_decal_picker::scenario_decal_picker(scenario_object_collection &collection) :
	m_move_position_task(new decal_move_position_task(collection)),
	m_rotate_task(new decal_rotate_task(collection)),
	m_collection(collection)
{
}

scenario_decal_picker::~scenario_decal_picker()
{
}

long scenario_decal_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;
	static scenario_decal_position_picker position_picker;
	static scenario_decal_rotate_picker rotate_picker;
	scenario_decal_attribute_picker *pickers[k_picker_count] = { &position_picker, &rotate_picker };
	scenario_decal const *decal = (scenario_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_decals_block);

	long type;
	real_point3d hit_pt;

	for (type = 0; type < k_picker_count; ++type)
	{
		if (pickers[type])
		{
			scenario_decal_attribute_picker *picker = pickers[type];

			if (picker->hit_test(*decal, origin, direction, &hit_pt))
			{
				update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
			}
		}
	}

	if (selection_type != NONE)
	{
		*hit_point = hit_pt;
	}

	return selection_type;
}

create_tool_move_task *scenario_decal_picker::get_move_task(long selection_type) const
{
	match_line_base(255);

	match_assert(THIS_FILE, __LINE__Var + 1, is_valid_selection_type(selection_type));

	if (selection_type == _picker_position)
	{
		return m_move_position_task.get();
	}

	if (selection_type == _picker_rotate)
	{
		return m_rotate_task.get();
	}

	return NULL;
}

bool scenario_decal_picker::is_valid_selection_type(long type) const
{
	return VALID_INDEX(type, k_picker_count);
}

bool scenario_decal_picker::suppress_modifier_keys_for_selection() const
{
	return true;
}

bool scenario_decal_picker::ignore_sphere_center_for_culling() const
{
	return true;
}

long scenario_decal_picker::get_default_type() const
{
	return _picker_position;
}

bool scenario_decal_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_decals_block);

	if (collision.type != NONE)
	{
		real_vector3d forward;

		perpendicular3d(&collision.plane.n, &forward);
		set_decal_forward_up(decal, forward, collision.plane.n);
	}

	return true;
}

void scenario_decal_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
	scenario_decal *decal = (scenario_decal *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_decals_block);

	set_decal_from_collision(decal, collision);
}

bool scenario_decal_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(322);

	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	scenario_decal const *decal = (scenario_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_decals_block);

	decal_get_object_sphere(*decal, position, radius);

	return true;
}

void scenario_decal_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	match_line_base(343);
	scenario_decal const *decal = (scenario_decal const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_decals_block);
	real_vector3d forward;
	real_vector3d up;

	render_marker_center(NULL, NULL, NULL, &decal->position, decal_get_object_radius(*decal), global_real_argb_white, 0, (selected || highlighted) && selected_type == _picker_position);
	if (get_decal_forward_up(*decal, &forward, &up))
	{
		real_matrix4x3 temp_basis;
		real_quaternion basis;

		matrix4x3_from_point_and_vectors(&temp_basis, global_origin3d, &forward, &up);
		matrix4x3_rotation_to_quaternion(&temp_basis, &basis);
		render_marker_axis(NULL, &basis, &camera_position, &decal->position, decal_get_object_radius(*decal), global_real_argb_cyan, 1, (selected || highlighted) && selected_type == _picker_rotate);
	}

	if (selected || highlighted)
	{
		s_editor_collision_result collision;
		real_point3d position = decal->position;
		real_euler_angles2d angles;
		real_vector3d direction;

		angles.yaw = decal->yaw * DECAL_YAW_SCALE;
		angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
		vector3d_from_euler_angles2d(&direction, &angles);
		point_from_line3d(&position, &direction, -DECAL_TEST_DISTANCE, &position);

		long camera_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&editor_render_camera.position));
		unsigned long *pvs = camera_cluster_index == NONE ? NULL : structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)camera_cluster_index);
		long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&position));

		if (cluster_index == NONE || !pvs || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, __LINE__Var + 54, pvs), cluster_index))
		{
			long definition_index = decal->palette_index == NONE ? NONE : TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, __LINE__Var + 56, global_scenario_get())->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;
			decal_editor_geometry decal_geometry;

			decal_geometry.bitmap_index = NONE;

			if (definition_index != NONE)
			{
				decal_new(definition_index, &position, &direction, 1.0f, true, NONE, &decal_geometry, NULL);

				if (decal_geometry.bitmap_index != NONE)
				{
					render_debug_end(false);
					rasterizer_transparent_geometry_begin();

					decal_definition const *decal_definition = definition_index == NONE ? NULL : (struct decal_definition const *)tag_get(DECAL_DEFINITION_TAG, definition_index);
					decal_editor_vertex vertices[k_decal_vertex_count] =
					{
						{ decal_geometry.positions[1], decal_geometry.texcoords[1], 0xffffffff },
						{ decal_geometry.positions[2], decal_geometry.texcoords[2], 0xffffffff },
						{ decal_geometry.positions[0], decal_geometry.texcoords[0], 0xffffffff },
						{ decal_geometry.positions[3], decal_geometry.texcoords[3], 0xffffffff }
					};
					IDirect3DPixelShader9 *old_pix_shader;

					rasterizer_set_texture_bitmap_data(0, TAG_BLOCK_GET_ELEMENT(&_assert_return((bitmap_group *)tag_get(BITMAP_GROUP_TAG, decal_definition->shader.map.index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((decal_definition->shader.decal.map.index))))", THIS_FILE, __LINE__Var + 88)->bitmaps, decal_geometry.bitmap_index, bitmap_data), 0.0f);
					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					rasterizer_submit_renderstate(195 /* D3DRS_DEPTHBIAS of version 9 */, 0);
					old_pix_shader = NULL;
					global_d3d_device->GetPixelShader(&old_pix_shader);
					global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_texture]);

					long geometry_index = rasterizer_dynamic_geometry_new(
						_rasterizer_dynamic_geometry_type_immediate,
						_rasterizer_dynamic_geometry_usage_raw_primitives,
						_rasterizer_dynamic_geometry_primitive_type_triangle_strip,
						_rasterizer_vertex_declaration_dynamic_unlit,
						sizeof(decal_editor_vertex),
						k_decal_vertex_count,
						rasterizer_dynamic_geometry_build_vertices_default,
						0,
						NULL,
						vertices);

					global_d3d_device->SetPixelShader(old_pix_shader);
					rasterizer_transparent_geometry_draw();
					rasterizer_transparent_geometry_end();
					render_debug_begin(false);
					render_debug_polygon_edges(decal_geometry.positions, k_decal_vertex_count, global_real_argb_blue);
				}
				else
				{
					render_debug_polygon_edges(decal_geometry.positions, k_decal_vertex_count, global_real_argb_white);
				}

				if (!editor_collision_test_vector(&position, &direction, 0, NONE, &collision))
				{
					render_debug_sphere(true, &decal->position, 0.1f, global_real_argb_red);
				}
			}
		}
	}
}
