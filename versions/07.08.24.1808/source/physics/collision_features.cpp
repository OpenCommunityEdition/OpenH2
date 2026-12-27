/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "render/render_debug.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\collision_features.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_QUADRILATERAL = 4
};

/* ---------- public code */

void collision_features_new(collision_feature_list *features)
{
	csmemset(features->count, 0, sizeof(features->count));
}

void collision_features_from_point(
	real_point3d const *point,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	long surface_index,
	byte flags,
	byte breakable_surface_index,
	short material_index,
	collision_feature_list *features)
{
	if (features->count[_collision_feature_sphere] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
	{
		collision_sphere *sphere = &features->spheres[features->count[_collision_feature_sphere]++];

		sphere->object_index = object_index;
		sphere->bsp_reference = bsp_reference;
		sphere->surface_index = surface_index;
		sphere->flags = flags;
		sphere->breakable_surface_index = breakable_surface_index;
		sphere->material_index = material_index;
		sphere->center = *point;
		sphere->radius = width;
	}

	if (height > 0.0f)
	{
		real z = point->z - height;

		if (features->count[_collision_feature_sphere] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
		{
			collision_sphere *sphere = &features->spheres[features->count[_collision_feature_sphere]++];

			sphere->object_index = object_index;
			sphere->bsp_reference = bsp_reference;
			sphere->surface_index = surface_index;
			sphere->flags = flags;
			sphere->breakable_surface_index = breakable_surface_index;
			sphere->material_index = material_index;
			set_real_point3d(&sphere->center, point->x, point->y, z);
			sphere->radius = width;
		}

		if (features->count[_collision_feature_cylinder] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
		{
			collision_cylinder *cylinder = &features->cylinders[features->count[_collision_feature_cylinder]++];

			cylinder->object_index = object_index;
			cylinder->bsp_reference = bsp_reference;
			cylinder->surface_index = surface_index;
			cylinder->flags = flags;
			cylinder->breakable_surface_index = breakable_surface_index;
			cylinder->material_index = material_index;
			set_real_point3d(&cylinder->base, point->x, point->y, z);
			set_real_vector3d(&cylinder->height, 0.0f, 0.0f, height);
			cylinder->width = width;
		}
	}
}

void collision_features_from_line(
	real_point3d const *point,
	real_vector3d const *vector,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	long surface_index,
	byte flags,
	byte breakable_surface_index,
	short material_index,
	collision_feature_list *features)
{
	if (features->count[_collision_feature_cylinder] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
	{
		collision_cylinder *cylinder = &features->cylinders[features->count[_collision_feature_cylinder]++];

		cylinder->object_index = object_index;
		cylinder->bsp_reference = bsp_reference;
		cylinder->surface_index = surface_index;
		cylinder->flags = flags;
		cylinder->breakable_surface_index = breakable_surface_index;
		cylinder->material_index = material_index;
		cylinder->base = *point;
		cylinder->height = *vector;
		cylinder->width = width;
	}

	if (height > 0.0f)
	{
		if (features->count[_collision_feature_cylinder] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
		{
			collision_cylinder *cylinder = &features->cylinders[features->count[_collision_feature_cylinder]++];

			cylinder->object_index = object_index;
			cylinder->bsp_reference = bsp_reference;
			cylinder->surface_index = surface_index;
			cylinder->flags = flags;
			cylinder->breakable_surface_index = breakable_surface_index;
			cylinder->material_index = material_index;
			set_real_point3d(&cylinder->base, point->x, point->y, point->z - height);
			cylinder->height = *vector;
			cylinder->width = width;
		}

		{
			real_vector2d n;

			perpendicular2d((real_vector2d const *)vector, &n);

			if (normalize2d(&n) != 0.0f)
			{
				real d = dot_product2d((real_vector2d const *)point, &n);
				real_point3d points[NUMBER_OF_VERTICES_PER_QUADRILATERAL];

				points[0] = *point;
				add_vectors3d((real_vector3d const *)point, vector, (real_vector3d *)&points[1]);
				points[2] = points[1];
				points[2].z -= height;
				points[3] = points[0];
				points[3].z -= height;

				if (features->count[_collision_feature_prism] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
				{
					collision_prism *prism = &features->prisms[features->count[_collision_feature_prism]++];

					prism->object_index = object_index;
					prism->bsp_reference = bsp_reference;
					prism->surface_index = surface_index;
					prism->flags = flags;
					prism->breakable_surface_index = breakable_surface_index;
					prism->material_index = material_index;
					set_real_vector3d(&prism->plane.n, n.i, n.j, 0.0f);
					prism->plane.d = d;
					prism->height = width;
					prism->projection_axis = projection_from_vector3d(&prism->plane.n);
					prism->projection_sign = projection_sign_from_vector3d(&prism->plane.n, prism->projection_axis);
					prism->point_count = NUMBER_OF_VERTICES_PER_QUADRILATERAL;
					for (short point_index = 0; point_index < prism->point_count; point_index++)
					{
						project_point3d(&points[point_index], prism->projection_axis, prism->projection_sign, &prism->points[point_index]);
					}
				}

				{
					real_point3d point1 = points[1];
					points[1] = points[3];
					points[3] = point1;
				}

				if (features->count[_collision_feature_prism] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
				{
					collision_prism *prism = &features->prisms[features->count[_collision_feature_prism]++];

					prism->object_index = object_index;
					prism->bsp_reference = bsp_reference;
					prism->surface_index = surface_index;
					prism->flags = flags;
					prism->breakable_surface_index = breakable_surface_index;
					prism->material_index = material_index;
					set_real_vector3d(&prism->plane.n, -n.i, -n.j, 0.0f);
					prism->plane.d = -d;
					prism->height = width;
					prism->projection_axis = projection_from_vector3d(&prism->plane.n);
					prism->projection_sign = projection_sign_from_vector3d(&prism->plane.n, prism->projection_axis);
					prism->point_count = NUMBER_OF_VERTICES_PER_QUADRILATERAL;
					for (short point_index = 0; point_index < prism->point_count; point_index++)
					{
						project_point3d(&points[point_index], prism->projection_axis, prism->projection_sign, &prism->points[point_index]);
					}
				}
			}
		}
	}
}

void collision_features_from_polygon(
	short point_count,
	real_point3d const *points,
	real_plane3d const *plane,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	long surface_index,
	byte flags,
	byte breakable_surface_index,
	short material_index,
	collision_feature_list *features)
{
	collision_prism *prism = NULL;

	match_assert(THIS_FILE, 253, point_count<=MAXIMUM_POINTS_PER_COLLISION_PRISM);

	if (features->count[_collision_feature_prism] < MAXIMUM_COLLISION_FEATURES_PER_TEST)
	{
		prism = &features->prisms[features->count[_collision_feature_prism]++];

		prism->object_index = object_index;
		prism->bsp_reference = bsp_reference;
		prism->surface_index = surface_index;
		prism->flags = flags;
		prism->breakable_surface_index = breakable_surface_index;
		prism->material_index = material_index;
		prism->plane = *plane;
		prism->height = width;
		prism->projection_axis = projection_from_vector3d(&prism->plane.n);
		prism->projection_sign = projection_sign_from_vector3d(&prism->plane.n, prism->projection_axis);
		prism->point_count = point_count;

		for (short point_index = 0; point_index < prism->point_count; point_index++)
		{
			project_point3d(&points[point_index], prism->projection_axis, prism->projection_sign, &prism->points[point_index]);
		}

		if (height > 0.0f && plane->n.k < 0.0f)
		{
			prism->plane.d -= height * prism->plane.n.k;
			if (prism->projection_axis != _z)
			{
				short component = global_projection3d_mappings[prism->projection_axis][prism->projection_sign][1] == _z;

				match_assert(THIS_FILE, 296, global_projection3d_mappings[prism->projection_axis][prism->projection_sign][component]==_z);
				for (short point_index = 0; point_index < prism->point_count; point_index++)
				{
					prism->points[point_index].n[component] -= height;
				}
			}
		}
	}
}

void collision_features_from_vertex(
	collision_bsp const *bsp,
	long vertex_index,
	real_matrix4x3 const *matrix,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	collision_feature_list *features)
{
	collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, vertex_index, collision_vertex const);
	match_assert(THIS_FILE, 322, vertex);
	collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, vertex->first_edge_index, collision_edge const);
	match_assert(THIS_FILE, 324, edge);
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, edge->surface_indices[0], collision_surface const);
	match_assert(THIS_FILE, 326, surface);
	real_point3d point;

	collision_features_from_point(
		matrix ? matrix4x3_transform_point(matrix, &vertex->point, &point) : &vertex->point,
		height,
		width,
		object_index,
		bsp_reference,
		edge->surface_indices[0],
		surface->flags,
		surface->breakable_surface_index,
		surface->material_index,
		features);
}

void collision_features_from_edge(
	collision_bsp const *bsp,
	long edge_index,
	real_matrix4x3 const *matrix,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	collision_feature_list *features)
{
	collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge const);
	match_assert(THIS_FILE, 355, edge);
	collision_surface const *surface0 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, edge->surface_indices[0], collision_surface const);
	collision_surface const *surface1 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, edge->surface_indices[1], collision_surface const);
	match_assert(THIS_FILE, 358, surface0 && surface1);

	if (surface0->plane_designator != surface1->plane_designator)
	{
		collision_vertex const *vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], collision_vertex const);
		collision_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], collision_vertex const);
		long plane0_index = surface0->plane_designator & k_bsp3d_plane_designator_index_mask;
		long plane1_index = surface1->plane_designator & k_bsp3d_plane_designator_index_mask;
		real_plane3d const *plane0 = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, plane0_index, real_plane3d const);
		real_plane3d const *plane1 = TAG_BLOCK_GET_ELEMENT(&bsp->bsp3d.planes, plane1_index, real_plane3d const);
		bool plane0_negated = (surface0->plane_designator & k_bsp3d_plane_designator_back_flag) != 0;
		bool plane1_negated = (surface1->plane_designator & k_bsp3d_plane_designator_back_flag) != 0;
		real_vector3d vector;

		vector_from_points3d(&vertex0->point, &vertex1->point, &vector);

		if (plane0_index == plane1_index ||
			(plane0_negated == plane1_negated && triple_product3d(&plane0->n, &plane1->n, &vector) > -_real_epsilon) ||
			(plane0_negated != plane1_negated && triple_product3d(&plane0->n, &plane1->n, &vector) < _real_epsilon))
		{
			real_point3d point;

			collision_features_from_line(
				matrix ? matrix4x3_transform_point(matrix, &vertex0->point, &point) : &vertex0->point,
				matrix ? matrix4x3_transform_vector(matrix, &vector, &vector) : &vector,
				height,
				width,
				object_index,
				bsp_reference,
				edge->surface_indices[0],
				surface0->flags,
				surface0->breakable_surface_index,
				surface0->material_index,
				features);
		}
	}
}

void collision_features_from_surface(
	collision_bsp const *bsp,
	long surface_index,
	real_matrix4x3 const *matrix,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	collision_feature_list *features)
{
	collision_surface const *surface;
	real_point3d points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
	short point_count;
	real_plane3d plane;

	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface const);
	point_count = collision_surface_polygon(bsp, surface_index, points);
	bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &plane);

	if (matrix)
	{
		for (short point_index = 0; point_index < point_count; point_index++)
		{
			matrix4x3_transform_point(matrix, &points[point_index], &points[point_index]);
		}

		matrix4x3_transform_plane(matrix, &plane, &plane);
	}

	collision_features_from_polygon(
		point_count,
		points,
		&plane,
		height,
		width,
		object_index,
		bsp_reference,
		surface_index,
		surface->flags,
		surface->breakable_surface_index,
		surface->material_index,
		features);
}

void collision_bsp_get_features_in_sphere(
	collision_bsp const *bsp,
	collision_bsp_test_sphere_result const *result,
	real_matrix4x3 const *matrix,
	real height,
	real width,
	long object_index,
	unsigned long bsp_reference,
	collision_feature_list *features)
{
	match_assert(THIS_FILE, 455, features->count[_collision_feature_sphere]>=0 && features->count[_collision_feature_sphere]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 456, features->count[_collision_feature_cylinder]>=0 && features->count[_collision_feature_cylinder]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 457, features->count[_collision_feature_prism]>=0 && features->count[_collision_feature_prism]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);

	for (long vertex_index_index = 0; vertex_index_index < result->vertex_count; vertex_index_index++)
	{
		collision_features_from_vertex(bsp, result->vertex_indices[vertex_index_index], matrix, height, width, object_index, bsp_reference, features);
	}

	for (long edge_index_index = 0; edge_index_index < result->edge_count; edge_index_index++)
	{
		collision_features_from_edge(bsp, result->edge_indices[edge_index_index], matrix, height, width, object_index, bsp_reference, features);
	}

	for (long surface_index_index = 0; surface_index_index < result->surface_count; surface_index_index++)
	{
		collision_features_from_surface(bsp, result->surface_indices[surface_index_index], matrix, height, width, object_index, bsp_reference, features);
	}
}

bool collision_sphere_test_point(collision_sphere const *sphere, real_point3d const *point, real *depth, real_plane3d *plane)
{
	real_vector3d center_to_point;
	real distance_squared;

	vector_from_points3d(&sphere->center, point, &center_to_point);
	distance_squared = magnitude_squared3d(&center_to_point);
	if (distance_squared < sphere->radius * sphere->radius)
	{
		real distance = square_root(distance_squared);

		if (distance > 0.0f)
		{
			scale_vector3d(&center_to_point, 1.0f / distance, &plane->n);
		}
		else
		{
			set_real_vector3d(&plane->n, 0.0f, 0.0f, 1.0f);
		}

		plane->d = dot_product3d((real_vector3d const *)&sphere->center, &plane->n) + sphere->radius;
		*depth = sphere->radius - distance;
		return true;
	}

	return false;
}

bool collision_cylinder_test_point(collision_cylinder const *cylinder, real_point3d const *point, real *depth, real_plane3d *plane)
{
	real_vector3d w;
	real wh;

	vector_from_points3d(&cylinder->base, point, &w);
	wh = dot_product3d(&w, &cylinder->height);
	if (wh >= 0.0f)
	{
		real hh = magnitude_squared3d(&cylinder->height);

		if (wh <= hh &&
			magnitude_squared3d(&w) * hh - wh * wh < cylinder->width * cylinder->width * hh)
		{
			real distance;
			real_vector3d scaled_height;

			if (hh > 0.0f)
			{
				scale_vector3d(&cylinder->height, wh / hh, &scaled_height);
				subtract_vectors3d(&w, &scaled_height, &plane->n);
			}
			else
			{
				plane->n = w;
			}

			distance = normalize3d(&plane->n);
			if (distance == 0.0f)
			{
				set_real_vector3d(&plane->n, 0.0f, 0.0f, 1.0f);
			}

			plane->d = dot_product3d((real_vector3d const *)&cylinder->base, &plane->n) + cylinder->width;
			*depth = cylinder->width - distance;
			return true;
		}
	}

	return false;
}

bool collision_prism_test_point(collision_prism const *prism, real_point3d const *point, real *depth, real_plane3d *plane)
{
	real distance = plane3d_distance_to_point(&prism->plane, point);

	if (distance >= 0.0f && distance < prism->height)
	{
		real_point3d point_on_plane;
		real_point2d projected_point;

		point_from_line3d(point, &prism->plane.n, -distance, &point_on_plane);
		project_point3d(&point_on_plane, prism->projection_axis, prism->projection_sign, &projected_point);

		for (long point_index = 0; point_index < prism->point_count; point_index++)
		{
			real_point2d const *p0 = &prism->points[point_index];
			real_point2d const *p1 = &prism->points[point_index + 1 < prism->point_count ? point_index + 1 : 0];
			real_vector2d e0;
			real_vector2d e1;

			vector_from_points2d(&projected_point, p0, &e0);
			vector_from_points2d(&projected_point, p1, &e1);
			if (cross_product2d(&e0, &e1) < 0.0f)
			{
				return false;
			}
		}

		plane->n = prism->plane.n;
		plane->d = prism->plane.d + prism->height;
		*depth = prism->height - distance;
		return true;
	}

	return false;
}

bool collision_features_test_point(collision_feature_list const *features, real_point3d const *point, collision_plane *collision)
{
	short deepest_feature_type;
	short deepest_feature_index;
	real deepest_feature_depth;
	real_plane3d deepest_feature_plane;
	short feature_type;
	short feature_index;
	real feature_depth;
	real_plane3d feature_plane;

	deepest_feature_type = NONE;
	deepest_feature_index = NONE;
	deepest_feature_depth = k_real_min;

	for (feature_type = 0; feature_type < NUMBER_OF_COLLISION_FEATURE_TYPES; feature_type++)
	{
		for (feature_index = 0; feature_index < features->count[feature_type]; feature_index++)
		{
			if (((feature_type == _collision_feature_sphere && collision_sphere_test_point(&features->spheres[feature_index], point, &feature_depth, &feature_plane)) ||
				(feature_type == _collision_feature_cylinder && collision_cylinder_test_point(&features->cylinders[feature_index], point, &feature_depth, &feature_plane)) ||
				(feature_type == _collision_feature_prism && collision_prism_test_point(&features->prisms[feature_index], point, &feature_depth, &feature_plane))) &&
				deepest_feature_depth < feature_depth)
			{
				deepest_feature_type = feature_type;
				deepest_feature_index = feature_index;
				deepest_feature_depth = feature_depth;
				deepest_feature_plane = feature_plane;
			}
		}
	}

	if (deepest_feature_type != NONE)
	{
		collision->t = deepest_feature_depth;
		collision->plane = deepest_feature_plane;
		switch (deepest_feature_type)
		{
		case _collision_feature_sphere:
		{
			collision_sphere const *sphere = &features->spheres[deepest_feature_index];

			collision->object_index = sphere->object_index;
			collision->bsp_reference = sphere->bsp_reference;
			collision->surface_index = sphere->surface_index;
			collision->flags = sphere->flags;
			collision->breakable_surface_index = sphere->breakable_surface_index;
			collision->material_index = sphere->material_index;
			break;
		}
		case _collision_feature_cylinder:
		{
			collision_cylinder const *cylinder = &features->cylinders[deepest_feature_index];

			collision->object_index = cylinder->object_index;
			collision->bsp_reference = cylinder->bsp_reference;
			collision->surface_index = cylinder->surface_index;
			collision->flags = cylinder->flags;
			collision->breakable_surface_index = cylinder->breakable_surface_index;
			collision->material_index = cylinder->material_index;
			break;
		}
		case _collision_feature_prism:
		{
			collision_prism const *prism = &features->prisms[deepest_feature_index];

			collision->object_index = prism->object_index;
			collision->bsp_reference = prism->bsp_reference;
			collision->surface_index = prism->surface_index;
			collision->flags = prism->flags;
			collision->breakable_surface_index = prism->breakable_surface_index;
			collision->material_index = prism->material_index;
			break;
		}
		}

		return true;
	}

	return false;
}

bool collision_sphere_test_vector(collision_sphere const *sphere, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane)
{
	bool hit = false;
	real_vector3d x;
	real xx_rr;

	vector_from_points3d(point, &sphere->center, &x);
	xx_rr = magnitude_squared3d(&x) - sphere->radius * sphere->radius;
	if (xx_rr <= 0.0f)
	{
		*t = 0.0f;
		hit = true;
	}
	else
	{
		real xv = dot_product3d(&x, vector);

		if (xv > 0.0f)
		{
			real vv = magnitude_squared3d(vector);
			real d = xv * xv - vv * xx_rr;

			if (d >= 0.0f)
			{
				real numerator = xv - square_root(d);

				if (numerator <= vv)
				{
					*t = numerator / vv;
					hit = true;
				}
			}
		}
	}

	if (hit)
	{
		real_vector3d scaled_vector;

		scale_vector3d(vector, *t, &scaled_vector);
		subtract_vectors3d(&scaled_vector, &x, &plane->n);
		if (normalize3d(&plane->n) == 0.0f)
		{
			set_real_vector3d(&plane->n, 0.0f, 0.0f, 1.0f);
		}

		plane->d = dot_product3d((real_vector3d const *)&sphere->center, &plane->n) + sphere->radius;
	}

	return hit;
}

bool collision_cylinder_test_vector(collision_cylinder const *cylinder, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane)
{
	real hh = magnitude_squared3d(&cylinder->height);
	real hv = dot_product3d(&cylinder->height, vector);
	real vv = magnitude_squared3d(vector);
	real a = hh * vv - hv * hv;

	if (a == 0.0f)
	{
		return false;
	}
	else
	{
		real_vector3d x;
		real hx;
		real vx;
		real xx;
		real ww;
		real b;
		real c;
		real d;

		vector_from_points3d(&cylinder->base, point, &x);
		hx = dot_product3d(&cylinder->height, &x);
		vx = dot_product3d(vector, &x);
		xx = magnitude_squared3d(&x);
		ww = cylinder->width * cylinder->width;
		b = hx * hv - hh * vx;
		c = (xx - ww) * hh - hx * hx;
		d = b * b - a * c;
		if (d < 0.0f)
		{
			return false;
		}
		else
		{
			real rd = square_root(d);
			real inverse_a = 1.0f / a;
			real t_in = (b - rd) * inverse_a;
			real t_out = (b + rd) * inverse_a;

			if (t_in > 1.0f || t_out < 0.0f)
			{
				return false;
			}
			else
			{
				t_in = FLOOR(t_in, 0.0f);
				t_out = MIN(t_out, 1.0f);
				if (hv != 0.0f)
				{
					real t0 = -hx / hv;
					real t1 = (hh - hx) / hv;

					if (hv > 0.0f)
					{
						if (t_in < t0)
						{
							t_in = t0;
						}
						if (t_out > t1)
						{
							t_out = t1;
						}
					}
					else
					{
						if (t_in < t1)
						{
							t_in = t1;
						}
						if (t_out > t0)
						{
							t_out = t0;
						}
					}

					if (t_in > t_out)
					{
						return false;
					}
				}
				else if (hx < 0.0f || hx > hh)
				{
					return false;
				}

				*t = t_in;

				{
					real_vector3d r1;

					point_from_line3d((real_point3d const *)&x, vector, *t, (real_point3d *)&r1);
					point_from_line3d((real_point3d const *)&r1, &cylinder->height, -dot_product3d(&cylinder->height, &r1) / hh, (real_point3d *)&plane->n);
				}

				if (normalize3d(&plane->n) == 0.0f)
				{
					set_real_vector3d(&plane->n, 1.0f, 0.0f, 0.0f);
				}

				plane->d = dot_product3d((real_vector3d const *)&cylinder->base, &plane->n) + cylinder->width;
			}
		}
	}

	return true;
}

bool collision_prism_test_vector(collision_prism const *prism, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane)
{
	real t_in = 0.0f;
	real t_out = 1.0f;
	real d = plane3d_distance_to_point(&prism->plane, point);
	real vn = dot_product3d(vector, &prism->plane.n);

	if (!realcmp(vn, 0.0f))
	{
		real oovn = 1.0f / vn;
		real t0 = -oovn * d;
		real t1 = -oovn * (d - prism->height);

		if (vn > 0.0f)
		{
			if (t_in < t0)
			{
				t_in = t0;
			}
			if (t_out > t1)
			{
				t_out = t1;
			}
		}
		else
		{
			if (t_in < t1)
			{
				t_in = t1;
			}
			if (t_out > t0)
			{
				t_out = t0;
			}
		}

		if (t_in > t_out)
		{
			return false;
		}
	}
	else if (d < 0.0f || d >= prism->height)
	{
		return false;
	}

	{
		real_point3d p3d;
		real_vector3d v3d;
		real_point2d p;
		real_vector2d v;

		point_from_line3d(point, &prism->plane.n, (-d), &p3d);
		point_from_line3d((real_point3d const *)vector, &prism->plane.n, -vn, (real_point3d *)&v3d);
		project_point3d(&p3d, prism->projection_axis, prism->projection_sign, &p);
		project_point3d((real_point3d const *)&v3d, prism->projection_axis, prism->projection_sign, (real_point2d *)&v);

		for (long point_index = 0; point_index < prism->point_count; point_index++)
		{
			real_point2d const *p0 = &prism->points[point_index];
			real_point2d const *p1 = &prism->points[point_index + 1 < prism->point_count ? point_index + 1 : 0];
			real_vector2d w;
			real_vector2d x;
			real vw;
			real wx;

			vector_from_points2d(p0, p1, &w);
			vector_from_points2d(p0, &p, &x);
			vw = cross_product2d(&v, &w);
			wx = cross_product2d(&w, &x);

			if (!realcmp(vw, 0.0f))
			{
				real t_edge = wx / vw;

				if (vw < 0.0f)
				{
					if (t_in < t_edge)
					{
						t_in = t_edge;
					}
				}
				else
				{
					if (t_out > t_edge)
					{
						t_out = t_edge;
					}
				}

				if (t_in > t_out)
				{
					return false;
				}
			}
			else if (wx < 0.0f)
			{
				return false;
			}
		}
	}

	*t = t_in;
	plane->n = prism->plane.n;
	plane->d = prism->plane.d + prism->height;

	return true;
}

bool collision_features_test_vector(collision_feature_list const *features, real_point3d const *point, real_vector3d const *vector, collision_plane *collision)
{
	short closest_feature_type;
	short closest_feature_index;
	real closest_feature_t;
	real_plane3d closest_feature_plane;
	short feature_type;
	short feature_index;
	real feature_t;
	real_plane3d feature_plane;

	closest_feature_type = NONE;
	closest_feature_index = NONE;
	closest_feature_t = k_real_max;

	for (feature_type = 0; feature_type < NUMBER_OF_COLLISION_FEATURE_TYPES; feature_type++)
	{
		for (feature_index = 0; feature_index < features->count[feature_type]; feature_index++)
		{
			if (((feature_type == _collision_feature_sphere && collision_sphere_test_vector(&features->spheres[feature_index], point, vector, &feature_t, &feature_plane)) ||
				(feature_type == _collision_feature_cylinder && collision_cylinder_test_vector(&features->cylinders[feature_index], point, vector, &feature_t, &feature_plane)) ||
				(feature_type == _collision_feature_prism && collision_prism_test_vector(&features->prisms[feature_index], point, vector, &feature_t, &feature_plane))) &&
				closest_feature_t > feature_t &&
				dot_product3d(vector, &feature_plane.n) < -_real_epsilon)
			{
				closest_feature_t = feature_t;
				closest_feature_type = feature_type;
				closest_feature_index = feature_index;
				closest_feature_plane = feature_plane;
			}
		}
	}

	if (closest_feature_type != NONE)
	{
		collision->t = closest_feature_t;
		point_from_line3d(point, vector, closest_feature_t, &collision->point);
		collision->plane = closest_feature_plane;
		switch (closest_feature_type)
		{
		case _collision_feature_sphere:
		{
			collision_sphere const *sphere = &features->spheres[closest_feature_index];

			collision->object_index = sphere->object_index;
			collision->bsp_reference = sphere->bsp_reference;
			collision->surface_index = sphere->surface_index;
			collision->flags = sphere->flags;
			collision->breakable_surface_index = sphere->breakable_surface_index;
			collision->material_index = sphere->material_index;
			break;
		}
		case _collision_feature_cylinder:
		{
			collision_cylinder const *cylinder = &features->cylinders[closest_feature_index];

			collision->object_index = cylinder->object_index;
			collision->bsp_reference = cylinder->bsp_reference;
			collision->surface_index = cylinder->surface_index;
			collision->flags = cylinder->flags;
			collision->breakable_surface_index = cylinder->breakable_surface_index;
			collision->material_index = cylinder->material_index;
			break;
		}
		case _collision_feature_prism:
		{
			collision_prism const *prism = &features->prisms[closest_feature_index];

			collision->object_index = prism->object_index;
			collision->bsp_reference = prism->bsp_reference;
			collision->surface_index = prism->surface_index;
			collision->flags = prism->flags;
			collision->breakable_surface_index = prism->breakable_surface_index;
			collision->material_index = prism->material_index;
			break;
		}
		}

		return true;
	}
	else
	{
		collision->t = 1.0f;
		point_from_line3d(point, vector, collision->t, &collision->point);

		return false;
	}
}

void render_debug_collision_sphere(collision_sphere const *sphere, real_argb_color const *color)
{
	render_debug_sphere(true, &sphere->center, sphere->radius, color);
}

void render_debug_collision_cylinder(collision_cylinder const *cylinder, real_argb_color const *color)
{
	render_debug_cylinder(true, &cylinder->base, &cylinder->height, cylinder->width, color);
}

void render_debug_collision_prism(collision_prism const *prism, real_argb_color const *color)
{
	real_point3d points[MAXIMUM_POINTS_PER_COLLISION_PRISM];
	long point_count = MIN(prism->point_count, MAXIMUM_POINTS_PER_COLLISION_PRISM);

	match_assert(THIS_FILE, 1109, prism->point_count<=MAXIMUM_POINTS_PER_COLLISION_PRISM);

	for (short point_index = 0; point_index < point_count; point_index++)
	{
		project_point2d(&prism->points[point_index], &prism->plane, prism->projection_axis, prism->projection_sign, &points[point_index]);
		point_from_line3d(&points[point_index], &prism->plane.n, (prism->height), &points[point_index]);
	}

	for (short point_index = 0; point_index < point_count; point_index++)
	{
		render_debug_line(true, &points[point_index], &points[(point_index + 1) % point_count], color);
	}
}

void render_debug_collision_features(collision_feature_list const *features)
{
	match_assert(THIS_FILE, 1138, features->count[_collision_feature_sphere]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 1139, features->count[_collision_feature_cylinder]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);
	match_assert(THIS_FILE, 1140, features->count[_collision_feature_prism]<=MAXIMUM_COLLISION_FEATURES_PER_TEST);

	for (short prism_index = 0; prism_index < features->count[_collision_feature_prism]; prism_index++)
	{
		collision_prism const *prism = &features->prisms[prism_index];

		render_debug_collision_prism(prism, global_real_argb_blue);
	}

	for (short cylinder_index = 0; cylinder_index < features->count[_collision_feature_cylinder]; cylinder_index++)
	{
		collision_cylinder const *cylinder = &features->cylinders[cylinder_index];

		render_debug_collision_cylinder(cylinder, global_real_argb_green);
	}

	for (short sphere_index = 0; sphere_index < features->count[_collision_feature_sphere]; sphere_index++)
	{
		collision_sphere const *sphere = &features->spheres[sphere_index];

		render_debug_collision_sphere(sphere, global_real_argb_red);
	}
}
