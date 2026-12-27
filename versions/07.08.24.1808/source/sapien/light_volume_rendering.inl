/* ---------- macros */

#define LIGHT_VOLUME_RENDERING_INL "e:\\h2v\\main\\source\\h2sapien\\light_volume_rendering.inl"

/* ---------- code */

real_point3d *point_from_line3d_ref(real_point3d const &point, real_vector3d const &vector, real t, real_point3d &result)
{
	return point_from_line3d(&point, &vector, t, &result);
}

real_point3d *matrix4x3_transform_point_ref(real_matrix4x3 const *matrix, real_point3d const &point, real_point3d &result)
{
	return matrix4x3_transform_point(matrix, &point, &result);
}

bool light_volume_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(74);

	match_assert(LIGHT_VOLUME_RENDERING_INL, __LINE__Var + 1, position);
	match_assert(LIGHT_VOLUME_RENDERING_INL, __LINE__Var + 2, radius);

	s_scenario_light const *light = (s_scenario_light const *)collection.get_element_direct_only_use_for_extreme_measures(object_index, &scenario_light_block);

	light_get_render_sphere(*light, position, radius);

	return true;
}

/* nothing calls it any more, and what it was is not known */
void light_volume_rendering_unused()
{
}

bitmap_data *light_get_rendered_gel(s_scenario_light const &light)
{
	match_line_base(147);
	bitmap_data *bitmap = light_definition_get_gel_bitmap(light_get_definition(light));

	if (global_light_volume_editing_flags->test_flag(_light_volume_dont_render_gel_bit) || !bitmap)
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_game_globals_rasterizer_data *rasterizer_game_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, rasterizer_data, 0, s_game_globals_rasterizer_data);

		match_assert(LIGHT_VOLUME_RENDERING_INL, __LINE__Var + 8, rasterizer_game_globals);
		bitmap = TAG_BLOCK_GET_ELEMENT(&_assert_return(bitmap_group_get(rasterizer_game_globals->default_textures[_bitmap_type_2d].index),
			"((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((rasterizer_game_globals->default_textures[_bitmap_type_2d].index))))", LIGHT_VOLUME_RENDERING_INL, __LINE__Var + 9)->bitmaps, 1, bitmap_data);
	}

	return bitmap;
}

/* The corners of the cross section of a light at a distance from its near plane. */
void calculate_light_plane_corners(s_scenario_light const &light, real_point3d const &origin, real_matrix4x3 const &transform, real_vector3d const &direction, real distance, real minimum_width, real_point3d (&result)[4])
{
	real plane_distance = origin.z + distance;
	real target_distance = direction.k;
	real t = plane_distance / target_distance;
	real width = MAX(minimum_width, light_get_projection_width(light, plane_distance));
	real height = light_get_aspect_ratio(light) * width;
	real_point3d corners[4] =
	{
		{ width / 2.0f, height / 2.0f, 0.0f },
		{ width / 2.0f, -height / 2.0f, 0.0f },
		{ -width / 2.0f, -height / 2.0f, 0.0f },
		{ -width / 2.0f, height / 2.0f, 0.0f }
	};

	std::for_each(corners, corners + 4, boost::bind(point_from_line3d_ref, _1, direction, t, _1));
	std::for_each(corners, corners + 4, boost::bind(matrix4x3_transform_point_ref, &transform, _1, _1));
	csmemcpy(result, corners, sizeof(corners));
}

void render_light_volume_plane(s_scenario_light const &light, real_point3d const &origin, real_matrix4x3 const &transform, real_vector3d const &direction, real distance, real minimum_width, real_argb_color const &color, real_argb_color const &line_color, bool render_gel)
{
	real_point3d corners[4];

	calculate_light_plane_corners(light, origin, transform, direction, distance, minimum_width, corners);

	if (valid_polygon3d(4, corners))
	{
		render_quad_z_fail_transparent(render_gel ? light_get_rendered_gel(light) : NULL, corners[0], corners[1], corners[2], corners[3], color, line_color, 0);
	}
}

/* Cuts a polygon with several planes, one after the other. */
long point3d_clip_to_planes(long plane_count, real_plane3d const *const planes, long point_count, real_point3d const *const points, long maximum_clipped_point_count, real_point3d *const clipped_points)
{
	std::vector<real_point3d> clipped_point_input(maximum_clipped_point_count);
	std::vector<real_point3d> clipped_point_output(maximum_clipped_point_count);

	std::copy(points, points + point_count, clipped_point_output.begin());

	long i;
	long clipped_point_count = point_count;

	for (i = 0; i < plane_count && clipped_point_count; ++i)
	{
		clipped_point_input.swap(clipped_point_output);
		clipped_point_count = plane3d_clip_polygon(&planes[i], false, 0.001f, clipped_point_count, &*clipped_point_input.begin(), maximum_clipped_point_count, &*clipped_point_output.begin());
	}

	std::copy(clipped_point_output.begin(), clipped_point_output.begin() + clipped_point_count, clipped_points);

	return clipped_point_count;
}

/* Draws the part of the structure that a light shines on. */
void render_projection(real_point3d const *near_corners, real_point3d const *far_corners, s_scenario_light const &light, real_argb_color const &color)
{
	if (light_get_type(light) != _light_type_spherical)
	{
		real_point3d position;
		real radius;

		light_get_render_sphere(light, &position, &radius);

		collision_bsp *bsp = global_collision_bsp_get();
		collision_bsp_test_sphere_result collision;

		if (collision_bsp_test_sphere(bsp, 0, NULL, &position, radius, &collision))
		{
			real_plane3d light_planes[6];
			real_matrix4x3 light_space_transform;

			light_get_local_transform(light, &light_space_transform);
			plane3d_from_points(&light_planes[1], &far_corners[0], &far_corners[1], &near_corners[1]);
			plane3d_from_points(&light_planes[2], &far_corners[1], &far_corners[2], &near_corners[2]);
			plane3d_from_points(&light_planes[0], &far_corners[2], &far_corners[3], &near_corners[3]);
			plane3d_from_points(&light_planes[3], &far_corners[3], &far_corners[0], &near_corners[0]);
			plane3d_from_point_and_normal(&light_planes[4], &light_space_transform.position, &light_space_transform.up);
			plane3d_negate(&light_planes[4], &light_planes[4]);
			plane3d_from_points(&light_planes[5], &far_corners[2], &far_corners[1], &far_corners[0]);

			for (long i = 0; i < collision.surface_count; ++i)
			{
				std::vector<real_point3d> vertices;
				long surface_index = collision.surface_indices[i];
				collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
				long first_edge_index = surface->first_edge_index;
				long edge_index = first_edge_index;

				do
				{
					collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
					bool next_side = edge->surface_indices[1] == collision.surface_indices[i] ? true : false;
					bool side = edge->surface_indices[0] == surface_index ? true : false;

					vertices.push_back(TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[side], collision_vertex)->point);
					edge_index = edge->edge_indices[next_side];
				}
				while (edge_index != first_edge_index);

				std::vector<real_point3d> clipped_vertices(vertices.size() + 6);
				long point_count = point3d_clip_to_planes(6, light_planes, vertices.size(), &*vertices.begin(), clipped_vertices.size(), &*clipped_vertices.begin());

				if (point_count)
				{
					for (long j = 0; j < point_count; ++j)
					{
						points_interpolate(&light.object.position, &clipped_vertices[j], 0.99f, &clipped_vertices[j]);
					}

					render_debug_polygon(&*clipped_vertices.begin(), (short)point_count, &color);
				}
			}
		}
	}
}
