/* ---------- headers */

#define DECORATORS_H "c:\\halo2\\source\\decorators\\decorators.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_windows.h"
#include "decorators/decorator_brushes.h"
#include "decorators/decorator_projected_decals.h"
#include "decorators/decorators.h"
#include "decorators/decoratorutils.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\decorators\\decorator_brushes.cpp"

enum
{
	k_decorator_brush_collision_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit),
	k_decorator_brush_single_delay = 350
};

static real k_decorator_brush_half_height = 0.5f;
static real const k_ground_normal_minimum_k = 0.6f;
static real const k_brush_density_tolerance = 0.01f;

enum e_decorator_undo_type
{
	_decorator_undo_deleted = 0,
	_decorator_undo_changed,
	_decorator_undo_added
};

/* ---------- structures */

struct s_decorator_brush_selection
{
	long cell_x;
	long cell_y;
	long cell_z;
	s_decorator_placement_reference reference;
};

struct s_decorator_brush_undo
{
	long type;
	s_decorator_placement_reference reference;
	s_decorator_placement placement;
};

struct s_decorator_brush_modified_cache_block
{
	long cache_block_index;
	long cell_x;
	long cell_y;
	long cell_z;
};

struct s_decorator_brush_type
{
	byte decorator_set_index;
	byte class_index;
	char permutation_index;
	char pad;
};

class c_decorator_brush
{
public:
	c_decorator_brush()
	{
		m_type.decorator_set_index = 0;
		m_type.class_index = 0;
		m_type.permutation_index = NONE;
	}

	void set(byte decorator_set_index, byte class_index, char permutation_index);
	void get(byte *decorator_set_index, byte *class_index, char *permutation_index) const;

	bool begin();
	void end();
	void undo();
	void clear_undo();
	void finish();

	byte choose_permutation() const;
	void get_axis(real_vector3d const *normal, real_vector3d *axis) const;
	bool project_onto_structure(real_point3d const *point, real_vector3d const *normal, real_point3d *result_point, real_vector3d *result_normal) const;

	long select(real_point3d const *point, real_vector3d const *axis, real radius, bool all_decorators);
	real_point3d get_selected_position(long selection_index) const;
	s_decorator_placement const &get_selected_placement(long selection_index) const;
	void set_selected_placement(long selection_index, s_decorator_placement const &placement);
	void delete_selected_placement(long selection_index);
	void add_placement(real_point3d const *point, real_vector3d const *normal);

	array_template<s_decorator_brush_selection> m_selection;
	array_template<s_decorator_brush_undo> m_undo;
	array_template<s_decorator_brush_modified_cache_block> m_modified_cache_blocks;
	s_decorator_brush_type m_type;

private:
	c_decorator_set_definition const *get_decorator_set() const;
	void get_bounds(real_point3d const *point, real_vector3d const *axis, real radius, real height, real_rectangle3d *bounds) const;
	void add_undo(long type, s_decorator_placement_reference const &reference, s_decorator_placement const &placement);
	void clear_modified_cache_blocks();
	void add_modified_cache_block(long cache_block_index, long cell_x, long cell_y, long cell_z);
};

/* ---------- globals */

static unsigned long g_last_single_time;
static c_decorator_brush g_decorator_brush;

#include "camera/observer.h"

/* ---------- public code */

/* Does nothing. That it is a method, which only decorator_brush_finish calls, is inferred from the Vista build of August 2007; the name is made up. */
void c_decorator_brush::finish()
{
}

void c_decorator_brush::set(
	byte decorator_set_index,
	byte class_index,
	char permutation_index)
{
	m_type.decorator_set_index = decorator_set_index;
	m_type.class_index = class_index;
	m_type.permutation_index = permutation_index;
}

void c_decorator_brush::get(
	byte *decorator_set_index,
	byte *class_index,
	char *permutation_index) const
{
	if (decorator_set_index != NULL)
	{
		*decorator_set_index = m_type.decorator_set_index;
	}
	if (class_index != NULL)
	{
		*class_index = m_type.class_index;
	}
	if (permutation_index != NULL)
	{
		*permutation_index = m_type.permutation_index;
	}
}

inline c_decorator_set_definition const *c_decorator_brush::get_decorator_set() const
{
	scenario *scenario = global_scenario_get();

	if (m_type.decorator_set_index < scenario->decorator_palette.count)
	{
		return c_decorator_set_definition::get(TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, m_type.decorator_set_index, tag_reference)->index);
	}

	return NULL;
}

/* The closest axis for normals that point up or down, otherwise the horizontal direction. */
void c_decorator_brush::get_axis(
	real_vector3d const *normal,
	real_vector3d *axis) const
{
	if (normal->k >= k_ground_normal_minimum_k)
	{
		set_real_vector3d(axis, 0.0f, 0.0f, 1.0f);
	}
	else if (normal->k <= -k_ground_normal_minimum_k)
	{
		set_real_vector3d(axis, 0.0f, 0.0f, -1.0f);
	}
	else
	{
		real scale = 1.0f / square_root(normal->i * normal->i + normal->j * normal->j);

		axis->k = 0.0f;
		axis->i = scale * normal->i;
		axis->j = scale * normal->j;
	}
}

void c_decorator_brush::get_bounds(
	real_point3d const *point,
	real_vector3d const *axis,
	real radius,
	real height,
	real_rectangle3d *bounds) const
{
	real_matrix4x3 matrix;

	perpendicular3d(axis, &matrix.forward);
	cross_product3d(axis, &matrix.forward, &matrix.left);
	matrix.up = *axis;
	matrix.position = *point;
	matrix.scale = 1.0f;

	bounds->x0 = bounds->x1 = point->x;
	bounds->y0 = bounds->y1 = point->y;
	bounds->z0 = bounds->z1 = point->z;

	for (long corner_index = 0; corner_index < 8; corner_index++)
	{
		real_point3d temp_point;
		real_point3d xformed_point;

		temp_point.x = TEST_FLAG(corner_index, 0) ? radius : -radius;
		temp_point.y = TEST_FLAG(corner_index, 1) ? radius : -radius;
		temp_point.z = TEST_FLAG(corner_index, 2) ? height * -0.5f : height * 0.5f;
		matrix4x3_transform_point(&matrix, &temp_point, &xformed_point);

		bounds->x0 = MIN(xformed_point.x, bounds->x0);
		bounds->y0 = MIN(xformed_point.y, bounds->y0);
		bounds->z0 = MIN(xformed_point.z, bounds->z0);
		bounds->x1 = MAX(xformed_point.x, bounds->x1);
		bounds->y1 = MAX(xformed_point.y, bounds->y1);
		bounds->z1 = MAX(xformed_point.z, bounds->z1);
	}
}

bool c_decorator_brush::begin()
{
	c_decorator_set_definition const *decorator_set = get_decorator_set();
	bool result = false;

	if (decorator_set != NULL && m_type.class_index < decorator_set->get_class_count())
	{
		long permutation_count = decorator_set->get_class(m_type.class_index).get_permutation_count();

		if (permutation_count > 0 &&
			(m_type.permutation_index == NONE || (m_type.permutation_index >= 0 && m_type.permutation_index < permutation_count)))
		{
			result = true;
		}
	}

	return result;
}

/* Builds the geometry of the cache blocks that the tool has changed. */
void c_decorator_brush::end()
{
	c_decorator_placement_definition &placement_definition = c_decorator_placement_definition::get_for_editing();

	for (unsigned long index = 0; index < m_modified_cache_blocks.size(); index++)
	{
		s_decorator_brush_modified_cache_block const &modified = m_modified_cache_blocks.element(index);

		placement_definition.build_cache_block(modified.cache_block_index, modified.cell_x, modified.cell_y, modified.cell_z);
	}
}

real_point3d c_decorator_brush::get_selected_position(long selection_index) const
{
	s_decorator_placement const &placement = get_selected_placement(selection_index);
	real_point3d placement_position = decompress_position(placement.x, placement.y, placement.z);

	placement_position.x += m_selection.element(selection_index).cell_x * k_decorator_block_size;
	placement_position.y += m_selection.element(selection_index).cell_y * k_decorator_block_size;
	placement_position.z += m_selection.element(selection_index).cell_z * k_decorator_block_size;

	return placement_position;
}

inline s_decorator_placement const &c_decorator_brush::get_selected_placement(long selection_index) const
{
	s_decorator_brush_selection const &selection = m_selection.element(selection_index);
	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(selection.reference.cache_block_index);

	return cache_block.get_placement(selection.reference.placement_index);
}

/* NONE: a random one, by the weights of the permutations */
byte c_decorator_brush::choose_permutation() const
{
	if (m_type.permutation_index == NONE)
	{
		long total_weight = 0;
		c_decorator_set_definition const *decorator_set = get_decorator_set();

		if (decorator_set != NULL && m_type.class_index < decorator_set->get_class_count())
		{
			c_decorator_class_definition const &decorator_class = decorator_set->get_class(m_type.class_index);
			long permutation_index;
			long random_weight;

			for (permutation_index = 0; permutation_index < decorator_class.get_permutation_count(); permutation_index++)
			{
				total_weight += decorator_class.get_permutation(permutation_index).get_distribution_weight();
			}

			random_weight = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 542, 0, (short)total_weight);

			for (permutation_index = 0; permutation_index < decorator_class.get_permutation_count(); permutation_index++)
			{
				random_weight -= decorator_class.get_permutation(permutation_index).get_distribution_weight();
				if (random_weight < 0)
				{
					return (byte)permutation_index;
				}
			}
		}

		return 0;
	}

	return m_type.permutation_index;
}

/* Gives a decal the permutation of the brush and a random sprite. */
void c_decorator_placement_definition::choose_projected_decal_permutation(s_decorator_projected_decal &decal)
{
	byte decorator_set_index;
	byte decorator_class_index;

	g_decorator_brush.get(&decorator_set_index, &decorator_class_index, NULL);
	decal.decorator_set_index = decorator_set_index;
	decal.class_index = decorator_class_index;
	decal.permutation_index = g_decorator_brush.choose_permutation();

	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(
		TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decorator_palette, (char)decal.decorator_set_index, tag_reference)->index);
	c_decorator_permutation_definition const &permutation = decorator_set->get_class(decal.class_index).get_permutation(decal.permutation_index);
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, decorator_set->get_shader_tag_index(permutation.get_shader_index()));
	long bitmap_group_index = NONE;

	shader_get_property(&shader->parameters, shader->shader_template.index, 0, 1, &bitmap_group_index);
	decal.sprite_index = 0;

	if (bitmap_group_index != NONE)
	{
		bitmap_group const *bitmaps = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

		if (bitmaps->sequences.count > 0)
		{
			bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&bitmaps->sequences, permutation.get_index(), bitmap_group_sequence);

			if (sequence->sprites.count > 0)
			{
				short sprite_count = (short)sequence->sprites.count;

				sprite_count--;
				decal.sprite_index = (byte)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 626, 0, sprite_count);
			}
		}
	}
}

bool c_decorator_brush::project_onto_structure(
	real_point3d const *point,
	real_vector3d const *normal,
	real_point3d *result_point,
	real_vector3d *result_normal) const
{
	collision_result collision;

	*result_point = *point;
	result_normal->i = -normal->i;
	result_normal->j = -normal->j;
	result_normal->k = -normal->k;
	point_from_line3d(result_point, normal, 0.5f, result_point);

	if (collision_test_vector(k_decorator_brush_collision_flags, result_point, result_normal, NONE, NONE, &collision))
	{
		*result_point = collision.point;
		*result_normal = collision.plane.n;

		return true;
	}

	return false;
}

void c_decorator_brush::clear_modified_cache_blocks()
{
	m_modified_cache_blocks.clear();
}

void c_decorator_brush::add_modified_cache_block(
	long cache_block_index,
	long cell_x,
	long cell_y,
	long cell_z)
{
	for (unsigned long index = 0; index < m_modified_cache_blocks.size(); index++)
	{
		if (m_modified_cache_blocks.element(index).cache_block_index == cache_block_index)
		{
			return;
		}
	}

	s_decorator_brush_modified_cache_block modified;

	modified.cache_block_index = cache_block_index;
	modified.cell_x = cell_x;
	modified.cell_y = cell_y;
	modified.cell_z = cell_z;
	m_modified_cache_blocks.add_element(&modified);
}

/* Selects the decorators of the brush, or all, in a flat cylinder. */
long c_decorator_brush::select(
	real_point3d const *point,
	real_vector3d const *axis,
	real radius,
	bool all_decorators)
{
	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	real_rectangle3d world_bounds;

	m_selection.clear();
	get_bounds(point, axis, radius, 1.0f, &world_bounds);
	c_decorator_placement_definition::get().query_intersect_cells(world_bounds);

	for (long visible_cell_index = 0; visible_cell_index < c_decorator_placement_definition::get_visible_cell_count(); visible_cell_index++)
	{
		s_visible_cell const &visible_cell = c_decorator_placement_definition::get_visible_cell(visible_cell_index);
		c_decorator_cell_collection const &collection = placement_definition.get_decorator_collection(visible_cell.cell_index);

		for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
		{
			s_decorator_group const &group = placement_definition.get_decorator_group(collection.m_first_group_index + group_index);

			if ((all_decorators || group.decorator_set_index == m_type.decorator_set_index) &&
				group.m_decorator_cache_block_index != NONE)
			{
				c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

				for (long placement_index = 0; placement_index < group.placement_count; placement_index++)
				{
					long absolute_placement_index = group.first_placement_index + placement_index;

					if (absolute_placement_index >= 0 && absolute_placement_index < cache_block.get_placement_count())
					{
						s_decorator_placement const &placement = cache_block.get_placement(absolute_placement_index);

						if (all_decorators ||
							(placement.class_index == m_type.class_index &&
								(m_type.permutation_index == NONE || m_type.permutation_index == placement.permutation_index)))
						{
							real_point3d placement_position = decompress_position(placement.x, placement.y, placement.z);
							real_point3d projected_point;
							real_vector3d delta;
							real distance;

							placement_position.x += visible_cell.center.x - k_decorator_block_half_size;
							placement_position.y += visible_cell.center.y - k_decorator_block_half_size;
							placement_position.z += visible_cell.center.z - k_decorator_block_half_size;

							vector_from_points3d(&placement_position, point, &delta);
							distance = dot_product3d(&delta, axis);
							point_from_line3d(point, axis, distance, &projected_point);
							vector_from_points3d(&projected_point, &placement_position, &delta);

							if (distance >= -k_decorator_brush_half_height && distance <= k_decorator_brush_half_height && magnitude3d(&delta) <= radius)
							{
								s_decorator_brush_selection result;

								result.reference.cache_block_index = group.m_decorator_cache_block_index;
								result.reference.group_index = collection.m_first_group_index + group_index;
								result.reference.placement_index = group.first_placement_index + placement_index;
								result.cell_x = real_to_long_floor(visible_cell.center.x * k_decorator_block_inverse_size);
								result.cell_y = real_to_long_floor(visible_cell.center.y * k_decorator_block_inverse_size);
								result.cell_z = real_to_long_floor(visible_cell.center.z * k_decorator_block_inverse_size);
								m_selection.add_element(&result);
							}
						}
					}
				}
			}
		}
	}

	return m_selection.size();
}

void c_decorator_brush::set_selected_placement(
	long selection_index,
	s_decorator_placement const &placement)
{
	s_decorator_brush_selection const &selection = m_selection.element(selection_index);
	c_decorator_placement_definition &placement_definition = c_decorator_placement_definition::get_for_editing();
	c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(selection.reference.cache_block_index);

	add_undo(_decorator_undo_changed, selection.reference, cache_block.get_placement(selection.reference.placement_index));
	add_modified_cache_block(selection.reference.cache_block_index, selection.cell_x, selection.cell_y, selection.cell_z);
	cache_block.set_placement(selection.reference.placement_index, placement);
}

void c_decorator_brush::delete_selected_placement(long selection_index)
{
	s_decorator_brush_selection const &selection = m_selection.element(selection_index);
	c_decorator_placement_definition &placement_definition = c_decorator_placement_definition::get_for_editing();
	c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(selection.reference.cache_block_index);

	add_undo(_decorator_undo_deleted, selection.reference, cache_block.get_placement(selection.reference.placement_index));
	add_modified_cache_block(selection.reference.cache_block_index, selection.cell_x, selection.cell_y, selection.cell_z);
	cache_block.delete_placement(selection.reference.placement_index);
	placement_definition.placement_was_deleted(selection.reference);

	for (unsigned long index = 0; index < m_selection.size(); index++)
	{
		if (index != selection_index)
		{
			s_decorator_brush_selection &other = m_selection.element(index);

			if (other.reference.cache_block_index == selection.reference.cache_block_index &&
				other.reference.placement_index > selection.reference.placement_index)
			{
				other.reference.placement_index--;
			}
		}
	}

	m_selection.delete_element(selection_index);
}

void c_decorator_brush::add_placement(
	real_point3d const *point,
	real_vector3d const *normal)
{
	c_decorator_placement_definition &placement_definition = c_decorator_placement_definition::get_for_editing();
	long cell_x = real_to_long_floor(point->x * k_decorator_block_inverse_size);
	long cell_y = real_to_long_floor(point->y * k_decorator_block_inverse_size);
	long cell_z = real_to_long_floor(point->z * k_decorator_block_inverse_size);
	s_decorator_placement placement;

	placement.class_index = m_type.class_index;
	placement.permutation_index = choose_permutation();

	c_decorator_permutation_definition const &permutation = get_decorator_set()->get_class(m_type.class_index).get_permutation(placement.permutation_index);

	if (normal->k >= k_ground_normal_minimum_k || !permutation.only_on_ground())
	{
		s_decorator_placement_reference handle;

		placement.x = (unsigned long)((point->x - cell_x * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
		placement.y = (unsigned long)((point->y - cell_y * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_XY_STEPS);
		placement.z = (unsigned long)((point->z - cell_z * k_decorator_block_size) * k_decorator_block_inverse_size * DECORATOR_POSITION_Z_STEPS);
		placement.compressed_up = compress_up_vector(normal->i, normal->j, normal->k);
		placement.compressed_rotation = permutation.upright() ? 8 : compress_rotation(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 441, 0.0f, 1.0f));
		placement.compressed_scale = compress_scale(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 442, 0.0f, 1.0f));
		placement.tint_interpolation = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 443, 0, 7);
		placement.lightmap_color = 0xff808080;
		placement.tint_color = 0xffffffff;
		placement.compressed_light_direction = compress_light_vector(0.0f, 0.0f, -1.0f);
		placement.light_intensity = 0.5f;
		placement_definition.update_placement_lighting(placement, cell_x, cell_y, cell_z);

		handle = placement_definition.add_placement(placement, cell_x, cell_y, cell_z, m_type.decorator_set_index);
		add_undo(_decorator_undo_added, handle, placement);
		add_modified_cache_block(handle.cache_block_index, cell_x, cell_y, cell_z);
	}
}

void decorator_brush_airbrush(
	real_point3d const *point,
	real_vector3d const *normal,
	real inner_radius,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		real_vector3d up;
		real_vector3d left;
		real_point3d target_position;
		real_vector3d target_normal;
		real distance;
		real angle;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		perpendicular3d(&brush_direction, &up);
		cross_product3d(&brush_direction, &up, &left);

		distance = (_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 684, 0.0f, radius));
		angle = (_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 685, 0.0f, k_full_circle));

		target_position = *point;
		scale_vector3d(&up, sin(angle) * distance, &up);
		scale_vector3d(&left, cos(angle) * distance, &left);
		target_position.x += left.i;
		target_position.x += up.i;
		target_position.y += left.j;
		target_position.y += up.j;
		target_position.z += left.k;
		target_position.z += up.k;

		if (g_decorator_brush.project_onto_structure(&target_position, &brush_direction, &target_position, &target_normal))
		{
			g_decorator_brush.add_placement(&target_position, &target_normal);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_airbrush_erase(
	real_point3d const *point,
	real_vector3d const *normal,
	real inner_radius,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);
		if (count > 0)
		{
			g_decorator_brush.delete_selected_placement(_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 723, 0, (short)(count - 1)));
		}

		g_decorator_brush.end();
	}
}

/* Adds or deletes decorators until there are density of them in a square world unit. */
void decorator_brush_density(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius,
	real density)
{
	real area = radius * radius * k_pi;

	if (g_decorator_brush.begin())
	{
		g_decorator_brush.m_modified_cache_blocks.clear();

		if (!realcmp(area, 0.0f))
		{
			real_vector3d brush_direction;
			long count;
			real current_density;

			g_decorator_brush.get_axis(normal, &brush_direction);
			count = g_decorator_brush.select(point, &brush_direction, radius, false);
			current_density = count / area;

			if (density - current_density > k_brush_density_tolerance)
			{
				real difference = density - current_density;
				long add_count = real_to_long_floor(difference * area);

				for (long index = 0; index < add_count; index++)
				{
					decorator_brush_airbrush(point, normal, radius, radius);
				}
			}
			else if (current_density - density > k_brush_density_tolerance)
			{
				real difference = current_density - density;
				long delete_count = real_to_long_floor(difference * area);

				for (long index = 0; index < delete_count; index++)
				{
					g_decorator_brush.delete_selected_placement(_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 773, 0, (short)(count - 1)));
					count--;
				}
			}
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_change_permutation(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		byte decorator_set_index;
		byte decorator_class_index;
		char decorator_permutation_index;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);

		/* every permutation of the class */
		g_decorator_brush.get(&decorator_set_index, &decorator_class_index, &decorator_permutation_index);
		g_decorator_brush.set(decorator_set_index, decorator_class_index, NONE);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);
		g_decorator_brush.set(decorator_set_index, decorator_class_index, decorator_permutation_index);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);

			placement.permutation_index = g_decorator_brush.choose_permutation();
			placement.tint_interpolation = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 810, 0, 8);
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

/* Not more than one in a short time, because the button stays down for some frames. */
void decorator_brush_add_single(
	real_point3d const *point,
	real_vector3d const *normal)
{
	unsigned long time = system_milliseconds();

	if (g_decorator_brush.begin() &&
		(g_last_single_time == 0 || time - g_last_single_time > k_decorator_brush_single_delay))
	{
		g_last_single_time = time;
		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.add_placement(point, normal);
		g_decorator_brush.end();
	}
}

void decorator_brush_delete_single(
	real_point3d const *point,
	real_vector3d const *normal)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		if (g_decorator_brush.select(point, &brush_direction, 0.05f, false) > 0)
		{
			g_decorator_brush.delete_selected_placement(0);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_set_scale(
	real_point3d const *point,
	real_vector3d const *normal,
	real inner_radius,
	real radius,
	real scale,
	real unused,
	real variation)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);

			/* the macro draws up to three random numbers */
			placement.compressed_scale = compress_scale(PIN(scale + _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 886, -variation, variation), 0.0f, 1.0f));
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_enlarge(
	real_point3d const *point,
	real_vector3d const *normal,
	real inner_radius,
	real radius,
	real amount,
	real unused,
	real variation)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);
			real scale = decompress_scale(placement.compressed_scale);

			placement.compressed_scale = compress_scale(PIN(scale + amount + _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 920, -variation, variation), 0.0f, 1.0f));
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_shrink(
	real_point3d const *point,
	real_vector3d const *normal,
	real inner_radius,
	real radius,
	real amount,
	real unused,
	real variation)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);
			real scale = decompress_scale(placement.compressed_scale);

			placement.compressed_scale = compress_scale(PIN((_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 953, -variation, variation)) + (scale - amount), 0.0f, 1.0f));
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_rotate_randomly(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);
			real rotation = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 982, 0.0f, 1.0f);

			placement.compressed_rotation = compress_rotation(rotation);
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_rotate_left(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);
			long rotation = placement.compressed_rotation - 1;

			if (rotation < 0)
			{
				rotation = 15;
			}
			placement.compressed_rotation = rotation;
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_rotate_right(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;
		long count;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);
		count = g_decorator_brush.select(point, &brush_direction, radius, false);

		for (long index = 0; index < count; index++)
		{
			s_decorator_placement placement = g_decorator_brush.get_selected_placement(index);
			long rotation = placement.compressed_rotation + 1;

			if (rotation >= 15)
			{
				rotation = 0;
			}
			placement.compressed_rotation = rotation;
			g_decorator_brush.set_selected_placement(index, placement);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_erase_all(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius)
{
	if (g_decorator_brush.begin())
	{
		real_vector3d brush_direction;

		g_decorator_brush.m_modified_cache_blocks.clear();
		g_decorator_brush.get_axis(normal, &brush_direction);

		for (long index = g_decorator_brush.select(point, &brush_direction, radius, true) - 1; index >= 0; index--)
		{
			g_decorator_brush.delete_selected_placement(index);
		}

		g_decorator_brush.end();
	}
}

void decorator_brush_debug_render(
	real_point3d const *point,
	real_vector3d const *normal,
	real radius,
	real_argb_color const *color,
	bool all_decorators)
{
	real_vector3d brush_direction;
	long count;

	g_decorator_brush.get_axis(normal, &brush_direction);
	count = g_decorator_brush.select(point, &brush_direction, radius, all_decorators);

	for (long index = 0; index < count; index++)
	{
		s_decorator_placement const &placement = g_decorator_brush.get_selected_placement(index);
		real_point3d position = g_decorator_brush.get_selected_position(index);
		real_vector3d up = decompress_up_vector(placement.compressed_up);

		render_debug_vector(false, &position, &up, 0.35f, color);
	}
}

void c_decorator_brush::clear_undo()
{
	m_undo.clear();
}

void c_decorator_brush::undo()
{
	c_decorator_placement_definition &placement_definition = c_decorator_placement_definition::get_for_editing();

	for (long undo_index = m_undo.size() - 1; undo_index >= 0; undo_index--)
	{
		s_decorator_brush_undo const &undo = m_undo.element(undo_index);
		c_decorator_cache_block &cache_block = placement_definition.get_decorator_cache_block(undo.reference.cache_block_index);

		switch (undo.type)
		{
		case _decorator_undo_deleted:
			cache_block.insert_placement(undo.placement, undo.reference.placement_index);
			placement_definition.placement_was_inserted(undo.reference);
			break;
		case _decorator_undo_changed:
			cache_block.set_placement(undo.reference.placement_index, undo.placement);
			break;
		case _decorator_undo_added:
			cache_block.delete_placement(undo.reference.placement_index);
			placement_definition.placement_was_deleted(undo.reference);
			break;
		}
	}

	m_undo.clear();
}

/* Nothing fills the list for undo any more. The parameters and the callers are inferred from the Vista build of August 2007, the name from the types that
	the callers give. */
void c_decorator_brush::add_undo(
	long type,
	s_decorator_placement_reference const &reference,
	s_decorator_placement const &placement)
{
}

/* Sapien calls it when the buttons of the mouse are released. The name is made up. */
void decorator_brush_finish(void)
{
	g_decorator_brush.finish();
}

void decorator_brush_set(
	byte decorator_set_index,
	byte class_index,
	char permutation_index)
{
	g_decorator_brush.set(decorator_set_index, class_index, permutation_index);
}

void decorator_brush_get(
	byte *decorator_set_index,
	byte *class_index,
	char *permutation_index)
{
	g_decorator_brush.get(decorator_set_index, class_index, permutation_index);
}

void decorator_brush_clear_undo(void)
{
	g_decorator_brush.m_undo.clear();
}

void decorator_brush_undo(void)
{
	g_decorator_brush.undo();
}

void decorator_rebuild_all(void)
{
	c_decorator_placement_definition::get_for_editing().rebuild(true, true, false);
}

/* The decorators around the point that the first user looks at. */
void decorator_brush_debug_render_at_camera(void)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		s_observer_result const *camera = observer_get_camera(user_index);
		collision_result collision;
		real_vector3d displacement;

		scale_vector3d(&camera->forward, 1000.0f, &displacement);

		if (collision_test_vector(k_decorator_brush_collision_flags, &camera->position, &displacement, NONE, NONE, &collision))
		{
			decorator_brush_debug_render(&collision.point, &collision.plane.n, 1.0f, global_real_argb_white, true);
		}
	}
}

/* The test of a triangle against a box around the origin is the one of Tomas Akenine-Moeller,
	"Fast 3D Triangle-Box Overlap Testing", from the code that he has published with it. */

bool plane_intersects_box(
	real_vector3d const *normal,
	real d,
	real_vector3d const *box_half_size)
{
	real_vector3d minimum;
	real_vector3d maximum;

	for (long axis = _x; axis <= _z; axis++)
	{
		if (normal->n[axis] > 0.0f)
		{
			minimum.n[axis] = -box_half_size->n[axis];
			maximum.n[axis] = box_half_size->n[axis];
		}
		else
		{
			minimum.n[axis] = box_half_size->n[axis];
			maximum.n[axis] = -box_half_size->n[axis];
		}
	}

	if (normal->n[0] * minimum.n[0] + normal->n[1] * minimum.n[1] + normal->n[2] * minimum.n[2] + d > 0.0f)
	{
		return false;
	}
	if (normal->n[0] * maximum.n[0] + normal->n[1] * maximum.n[1] + normal->n[2] * maximum.n[2] + d >= 0.0f)
	{
		return true;
	}

	return false;
}

#define FIND_MINIMUM_AND_MAXIMUM(x0, x1, x2, minimum, maximum) \
	minimum = maximum = x0; \
	if (x1 < minimum) minimum = x1; \
	if (x1 > maximum) maximum = x1; \
	if (x2 < minimum) minimum = x2; \
	if (x2 > maximum) maximum = x2;

#define AXISTEST_X01(edge, absolute_edge) \
	p0 = edge.n[2] * triangle[0].n[1] - edge.n[1] * triangle[0].n[2]; \
	p2 = edge.n[2] * triangle[2].n[1] - edge.n[1] * triangle[2].n[2]; \
	if (p0 < p2) { minimum = p0; maximum = p2; } else { minimum = p2; maximum = p0; } \
	radius = absolute_edge.n[2] * box_half_size->n[1] + absolute_edge.n[1] * box_half_size->n[2]; \
	if (minimum > radius || maximum < -radius) return false;
#define AXISTEST_X2(edge, absolute_edge) \
	p0 = edge.n[2] * triangle[0].n[1] - edge.n[1] * triangle[0].n[2]; \
	p1 = edge.n[2] * triangle[1].n[1] - edge.n[1] * triangle[1].n[2]; \
	if (p0 < p1) { minimum = p0; maximum = p1; } else { minimum = p1; maximum = p0; } \
	radius = absolute_edge.n[2] * box_half_size->n[1] + absolute_edge.n[1] * box_half_size->n[2]; \
	if (minimum > radius || maximum < -radius) return false;
#define AXISTEST_Y02(edge, absolute_edge) \
	p0 = -edge.n[2] * triangle[0].n[0] + edge.n[0] * triangle[0].n[2]; \
	p2 = -edge.n[2] * triangle[2].n[0] + edge.n[0] * triangle[2].n[2]; \
	if (p0 < p2) { minimum = p0; maximum = p2; } else { minimum = p2; maximum = p0; } \
	radius = absolute_edge.n[2] * box_half_size->n[0] + absolute_edge.n[0] * box_half_size->n[2]; \
	if (minimum > radius || maximum < -radius) return false;
#define AXISTEST_Y1(edge, absolute_edge) \
	p0 = -edge.n[2] * triangle[0].n[0] + edge.n[0] * triangle[0].n[2]; \
	p1 = -edge.n[2] * triangle[1].n[0] + edge.n[0] * triangle[1].n[2]; \
	if (p0 < p1) { minimum = p0; maximum = p1; } else { minimum = p1; maximum = p0; } \
	radius = absolute_edge.n[2] * box_half_size->n[0] + absolute_edge.n[0] * box_half_size->n[2]; \
	if (minimum > radius || maximum < -radius) return false;
#define AXISTEST_Z12(edge, absolute_edge) \
	p1 = edge.n[1] * triangle[1].n[0] - edge.n[0] * triangle[1].n[1]; \
	p2 = edge.n[1] * triangle[2].n[0] - edge.n[0] * triangle[2].n[1]; \
	if (p2 < p1) { minimum = p2; maximum = p1; } else { minimum = p1; maximum = p2; } \
	radius = absolute_edge.n[1] * box_half_size->n[0] + absolute_edge.n[0] * box_half_size->n[1]; \
	if (minimum > radius || maximum < -radius) return false;
#define AXISTEST_Z0(edge, absolute_edge) \
	p0 = edge.n[1] * triangle[0].n[0] - edge.n[0] * triangle[0].n[1]; \
	p1 = edge.n[1] * triangle[1].n[0] - edge.n[0] * triangle[1].n[1]; \
	if (p0 < p1) { minimum = p0; maximum = p1; } else { minimum = p1; maximum = p0; } \
	radius = absolute_edge.n[1] * box_half_size->n[0] + absolute_edge.n[0] * box_half_size->n[1]; \
	if (minimum > radius || maximum < -radius) return false;

bool triangle_intersects_box(
	real_point3d const *box_center,
	real_vector3d const *box_half_size,
	real_point3d const *triangle)
{
	real_vector3d edge0;
	real_vector3d edge1;
	real_vector3d edge2;
	real_vector3d absolute_edge;
	real_vector3d normal;
	real minimum;
	real maximum;
	real p0;
	real p1;
	real p2;
	real radius;
	real d;

	/* the triangle is in the space of the box already */
	vector_from_points3d(&triangle[0], &triangle[1], &edge0);
	vector_from_points3d(&triangle[1], &triangle[2], &edge1);
	vector_from_points3d(&triangle[2], &triangle[0], &edge2);

	absolute_edge.n[0] = (real)fabs((double)edge0.n[0]);
	absolute_edge.n[1] = (real)fabs((double)edge0.n[1]);
	absolute_edge.n[2] = (real)fabs((double)edge0.n[2]);
	AXISTEST_X01(edge0, absolute_edge);
	AXISTEST_Y02(edge0, absolute_edge);
	AXISTEST_Z12(edge0, absolute_edge);

	absolute_edge.n[0] = (real)fabs((double)edge1.n[0]);
	absolute_edge.n[1] = (real)fabs((double)edge1.n[1]);
	absolute_edge.n[2] = (real)fabs((double)edge1.n[2]);
	AXISTEST_X01(edge1, absolute_edge);
	AXISTEST_Y02(edge1, absolute_edge);
	AXISTEST_Z0(edge1, absolute_edge);

	absolute_edge.n[0] = (real)fabs((double)edge2.n[0]);
	absolute_edge.n[1] = (real)fabs((double)edge2.n[1]);
	absolute_edge.n[2] = (real)fabs((double)edge2.n[2]);
	AXISTEST_X2(edge2, absolute_edge);
	AXISTEST_Y1(edge2, absolute_edge);
	AXISTEST_Z12(edge2, absolute_edge);

	FIND_MINIMUM_AND_MAXIMUM(triangle[0].n[0], triangle[1].n[0], triangle[2].n[0], minimum, maximum);
	if (minimum > box_half_size->n[0] || maximum < -box_half_size->n[0])
	{
		return false;
	}
	FIND_MINIMUM_AND_MAXIMUM(triangle[0].n[1], triangle[1].n[1], triangle[2].n[1], minimum, maximum);
	if (minimum > box_half_size->n[1] || maximum < -box_half_size->n[1])
	{
		return false;
	}
	FIND_MINIMUM_AND_MAXIMUM(triangle[0].n[2], triangle[1].n[2], triangle[2].n[2], minimum, maximum);
	if (minimum > box_half_size->n[2] || maximum < -box_half_size->n[2])
	{
		return false;
	}

	normal.n[0] = edge0.n[1] * edge1.n[2] - edge0.n[2] * edge1.n[1];
	normal.n[1] = edge0.n[2] * edge1.n[0] - edge0.n[0] * edge1.n[2];
	normal.n[2] = edge0.n[0] * edge1.n[1] - edge0.n[1] * edge1.n[0];
	d = -(normal.n[0] * triangle[0].n[0] + normal.n[1] * triangle[0].n[1] + normal.n[2] * triangle[0].n[2]);

	if (plane_intersects_box(&normal, d, box_half_size))
	{
		return true;
	}

	return false;
}
