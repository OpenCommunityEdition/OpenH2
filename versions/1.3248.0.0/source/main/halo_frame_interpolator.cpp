/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
bool cinematic_in_progress(void);
#include "main/halo_frame_interpolator.h"
#include "math/real_math.h"
void matrix4x3_identity(real_matrix4x3 *matrix);
void matrix4x3_rotation_from_quaternion(real_matrix4x3 *matrix, real_quaternion const *quaternion);
void matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion);
void matrix4x3_from_point_and_vectors(real_matrix4x3 *matrix, real_point3d const *point, real_vector3d const *forward, real_vector3d const *up);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\halo_frame_interpolator.cpp"
#define STATIC_ARRAYS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h"

#ifndef VALID_INDEX
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#endif

#ifndef FLAG
#define FLAG(bit) (1 << (bit))
#endif

#ifndef BIT_VECTOR_TEST_FLAG
#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#endif

#ifndef BIT_VECTOR_SET_FLAG
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))
#endif

enum
{
	MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4,
	MAXIMUM_NODES_PER_MODEL = 255,
	k_maximum_number_of_objects = 2048
};

static real const k_interpolation_distance_squared_threshold = 900.0f;

/* ---------- types */

#undef match_assert
#define match_assert(file, line, expression) do { if (!(expression)) { match_display_assert(file, line, false, #expression, true); } } while (0)

template<typename t_type>
static inline t_type _match_assert_return(char const *file, long line, char const *expression, t_type value)
{
	if (!value)
	{
		match_display_assert(file, line, false, expression, true);
	}
	return value;
}

#define match_assert_return(file, line, expression) _match_assert_return((file), (line), #expression, (expression))

template<long t_type_maximum_count>
class c_static_flags
{
public:
	void clear(void)
	{
		csmemset(m_flags, 0, sizeof(m_flags));
	}

	void set(long index, bool value)
	{
		match_assert(STATIC_ARRAYS_H, 1890, VALID_INDEX(index, t_type_maximum_count));

		BIT_VECTOR_SET_FLAG(match_assert_return(STATIC_ARRAYS_H, 1891, m_flags), index, value);
	}

	bool test(long index) const
	{
		match_assert(STATIC_ARRAYS_H, 1900, VALID_INDEX(index, t_type_maximum_count));

		return BIT_VECTOR_TEST_FLAG(match_assert_return(STATIC_ARRAYS_H, 1902, m_flags), index);
	}

private:
	unsigned long m_flags[BIT_VECTOR_SIZE_IN_LONGS(t_type_maximum_count)];
};

struct s_object_datum_header
{
	unsigned long datum_header;
	unsigned long flags;
};

struct s_object_interpolation_data
{
	long object_index;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_point3d center;
	real_point3d bounding_sphere_center;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
};

struct s_first_person_weapon_interpolation_data
{
	long weapon_object_index;
	long nodes_count;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
};

struct s_position_interpolation_data
{
	bool valid;
	real_matrix4x3 matrix;
};

struct s_frame_data
{
	bool valid;
	s_object_interpolation_data objects[k_maximum_number_of_objects];
	s_first_person_weapon_interpolation_data first_person_weapons[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS][S3D_INTERPOLATION_FIRST_PERSON_WEAPON_SLOT_COUNT];
	s_position_interpolation_data positions[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS][S3D_INTERPOLATION_POSITIONS_COUNT];
};

/* ---------- external declarations */

extern "C" void *memcpy(void *destination, void const *source, size_t size);

int shell_application_type(void);
real game_time_get_interpolation_delta(void);
void *object_get_and_verify_type(long object_index, unsigned long type_mask);
void *object_try_and_get_and_verify_type(long object_index, unsigned long type_mask);
real_matrix4x3 *object_get_node_matrices(long object_index, long *out_node_count);
void quaternions_interpolate_and_normalize(real_quaternion const *a, real_quaternion const *b, real t, real_quaternion *result);
void scalars_interpolate(real a, real b, real t, real *result);
void points_interpolate(real_point3d const *a, real_point3d const *b, real t, real_point3d *result);

/* ---------- prototypes */

static void clear_frame_data(s_frame_data *frame_data);
static void interpolate_matrix4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, real t, real_matrix4x3 *result);
static void *try_get_object_for_interpolation(long object_index, long *out_absolute_index);

/* ---------- globals */

bool g_interpolation_enabled = true;
s_frame_data *g_frame_data_storage = NULL;
s_frame_data *g_frame_data_prev = NULL;
s_frame_data *g_frame_data_curr = NULL;
s_frame_data *g_frame_data_intermediate = NULL;
real g_interpolation_delta = 0.0f;
bool g_update_in_progress = false;
c_static_flags<k_maximum_number_of_objects> g_objects_updated_this_frame;
c_static_flags<k_maximum_number_of_objects> g_objects_skipped_this_frame;

/* ---------- code */

void halo_frame_interpolator_initialize(void)
{
	if (shell_application_type() == 0)
	{
		g_interpolation_enabled = false;
		return;
	}

	g_frame_data_storage = (s_frame_data *)debug_malloc(sizeof(s_frame_data) * 2, 0, THIS_FILE, 216, "interpolation", "", "g_frame_data_storage");
	g_frame_data_intermediate = (s_frame_data *)debug_malloc(sizeof(s_frame_data), 0, THIS_FILE, 217, "interpolation", "", "g_frame_data_intermediate");
	g_frame_data_prev = &g_frame_data_storage[0];
	g_frame_data_curr = &g_frame_data_storage[1];
}

void halo_frame_interpolator_dispose(void)
{
	if (g_frame_data_storage != NULL)
	{
		debug_free(g_frame_data_storage, THIS_FILE, 225);
	}
	if (g_frame_data_intermediate != NULL)
	{
		debug_free(g_frame_data_intermediate, THIS_FILE, 226);
	}
	g_frame_data_storage = NULL;
	g_frame_data_intermediate = NULL;
}

void halo_frame_interpolator_clear(void)
{
	if (g_frame_data_storage != NULL)
	{
		csmemset(g_frame_data_storage, 0, sizeof(s_frame_data) * 2);
		csmemset(g_frame_data_intermediate, 0, sizeof(s_frame_data));
		g_objects_updated_this_frame.clear();
		g_objects_skipped_this_frame.clear();
		clear_frame_data(g_frame_data_prev);
		clear_frame_data(g_frame_data_curr);
		clear_frame_data(g_frame_data_intermediate);
		g_interpolation_delta = 0.0f;
		g_update_in_progress = false;
	}
}

void halo_frame_interpolator_update_begin(void)
{
	if (g_frame_data_storage != NULL)
	{
		match_assert(THIS_FILE, 241, !g_update_in_progress);

		s_frame_data *temp = g_frame_data_prev;
		g_frame_data_prev = g_frame_data_curr;
		g_frame_data_curr = temp;
		g_update_in_progress = true;
		clear_frame_data(temp);
		g_objects_updated_this_frame.clear();
	}
}

void halo_frame_interpolator_update_end(void)
{
	if (g_frame_data_storage != NULL)
	{
		for (long i = 0; i < k_maximum_number_of_objects; i++)
		{
			if (!g_objects_updated_this_frame.test(i) && !g_objects_skipped_this_frame.test(i))
			{
				memcpy(&g_frame_data_curr->objects[i], &g_frame_data_prev->objects[i], sizeof(s_object_interpolation_data));
				g_objects_skipped_this_frame.set(i, true);
			}
		}

		match_assert(THIS_FILE, 277, g_update_in_progress);

		g_update_in_progress = false;
		g_frame_data_curr->valid = true;
	}
}

void halo_frame_interpolator_update_delta(void)
{
	g_interpolation_delta = game_time_get_interpolation_delta();
}

real halo_frame_interpolator_get_delta(void)
{
	if (g_update_in_progress)
	{
		return 0.0f;
	}

	return game_time_get_interpolation_delta();
}

bool halo_frame_interpolator_is_updating(void)
{
	return !g_update_in_progress;
}

void halo_frame_interpolator_invalidate_object(long object_index)
{
	if (g_frame_data_storage != NULL && g_update_in_progress)
	{
		long absolute_index = (unsigned short)object_index;
		if (absolute_index < k_maximum_number_of_objects)
		{
			if (g_frame_data_prev->objects[absolute_index].object_index == object_index)
			{
				g_frame_data_prev->objects[absolute_index].object_index = NONE;
			}
			g_objects_updated_this_frame.set(absolute_index, false);
			g_objects_skipped_this_frame.set(absolute_index, false);
		}
	}
}

void halo_frame_interpolator_store_object_data(
	long object_index,
	real_matrix4x3 const *node_matrices,
	long nodes_count,
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up,
	real_point3d const *center,
	real_point3d const *bounding_sphere_center)
{
	if (g_frame_data_storage != NULL && g_update_in_progress)
	{
		match_assert(THIS_FILE, 344, node_matrices);

		long absolute_index = (unsigned short)object_index;
		if (absolute_index < k_maximum_number_of_objects)
		{
			s_object_datum_header *object = (s_object_datum_header *)object_get_and_verify_type(object_index, (unsigned long)NONE);
			if ((object->flags & 1) == 0)
			{
				match_assert(THIS_FILE, 356, nodes_count >= 0 && nodes_count < MAXIMUM_NODES_PER_MODEL);

				memcpy(g_frame_data_curr->objects[absolute_index].node_matrices, node_matrices, (size_t)nodes_count * sizeof(real_matrix4x3));
				g_frame_data_curr->objects[absolute_index].object_index = object_index;
				g_frame_data_curr->objects[absolute_index].position = *position;
				g_frame_data_curr->objects[absolute_index].forward = *forward;
				g_frame_data_curr->objects[absolute_index].up = *up;
				g_frame_data_curr->objects[absolute_index].center = *center;
				g_frame_data_curr->objects[absolute_index].bounding_sphere_center = *bounding_sphere_center;
				g_objects_updated_this_frame.set(static_cast<unsigned short>(absolute_index), true);
				g_objects_skipped_this_frame.set(static_cast<unsigned short>(absolute_index), false);
			}
			else
			{
				g_frame_data_curr->objects[absolute_index].object_index = NONE;
			}
		}
	}
}

void halo_frame_interpolator_store_first_person_weapon_nodes(
	long local_player_index,
	long weapon_object_index,
	long slot,
	real_matrix4x3 const *node_matrices,
	long nodes_count)
{
	if (g_frame_data_storage != NULL && g_update_in_progress)
	{
		match_assert(THIS_FILE, 389, node_matrices);
		match_assert(THIS_FILE, 390, nodes_count >= 0 && nodes_count < MAXIMUM_NODES_PER_MODEL);
		match_assert(THIS_FILE, 391, local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

		memcpy(g_frame_data_curr->first_person_weapons[local_player_index][slot].node_matrices, node_matrices, (size_t)nodes_count * sizeof(real_matrix4x3));
		g_frame_data_curr->first_person_weapons[local_player_index][slot].weapon_object_index = weapon_object_index;
		g_frame_data_curr->first_person_weapons[local_player_index][slot].nodes_count = nodes_count;
	}
}

void halo_frame_interpolator_reset_first_person_weapon_nodes(long local_player_index, long slot)
{
	match_assert(THIS_FILE, 727, slot >= 0 && slot < S3D_INTERPOLATION_FIRST_PERSON_WEAPON_SLOT_COUNT);
	match_assert(THIS_FILE, 728, local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (g_frame_data_storage != NULL)
	{
		g_frame_data_curr->first_person_weapons[local_player_index][slot].nodes_count = 0;
	}
}

static inline real_vector3d *vector_from_points3d_hfi(real_point3d const *a, real_point3d const *b, real_vector3d *result)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1272, a && b && result);
	result->i = b->n[0] - a->n[0];
	result->j = b->n[1] - a->n[1];
	result->k = b->n[2] - a->n[2];
	return result;
}

static inline real distance_squared3d_hfi(real_point3d const *a, real_point3d const *b)
{
	real_vector3d v;
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1369, a && b);
	return magnitude_squared3d(vector_from_points3d_hfi(a, b, &v));
}

bool halo_frame_interpolator_get_interpolated_object_node_matrices(long object_index, real_matrix4x3 *node_matrices, long *out_node_count)
{
	long absolute_index;
	if (try_get_object_for_interpolation(object_index, &absolute_index) == NULL)
	{
		return false;
	}

	object_get_node_matrices(object_index, out_node_count);

	for (long i = 0; i < *out_node_count; i++)
	{
		if (distance_squared3d_hfi(&g_frame_data_prev->objects[absolute_index].node_matrices[i].position, &g_frame_data_curr->objects[absolute_index].node_matrices[i].position) < k_interpolation_distance_squared_threshold)
		{
			interpolate_matrix4x3(&g_frame_data_prev->objects[absolute_index].node_matrices[i], &g_frame_data_curr->objects[absolute_index].node_matrices[i], g_interpolation_delta, &node_matrices[i]);
		}
		else
		{
			node_matrices[i] = g_frame_data_curr->objects[absolute_index].node_matrices[i];
		}
	}

	return true;
}

bool halo_frame_interpolator_get_object_node_matrices(long object_index, real_matrix4x3 const **out_node_matrices, long *out_node_count)
{
	long absolute_index;
	if (try_get_object_for_interpolation(object_index, &absolute_index) == NULL)
	{
		return false;
	}

	object_get_node_matrices(object_index, out_node_count);
	*out_node_matrices = g_frame_data_intermediate->objects[absolute_index].node_matrices;

	for (long i = 0; i < *out_node_count; i++)
	{
		if (distance_squared3d_hfi(&g_frame_data_prev->objects[absolute_index].node_matrices[i].position, &g_frame_data_curr->objects[absolute_index].node_matrices[i].position) < k_interpolation_distance_squared_threshold)
		{
			interpolate_matrix4x3(
				&g_frame_data_prev->objects[absolute_index].node_matrices[i],
				&g_frame_data_curr->objects[absolute_index].node_matrices[i],
				g_interpolation_delta,
				const_cast<real_matrix4x3 *>(&(*out_node_matrices)[i]));
		}
		else
		{
			const_cast<real_matrix4x3 *>((*out_node_matrices))[i] = g_frame_data_curr->objects[absolute_index].node_matrices[i];
		}
	}

	return true;
}

bool object_get_interpolated_node_matrix(long object_index, long node_index, real_matrix4x3 *out_matrix)
{
	long absolute_index;
	if (try_get_object_for_interpolation(object_index, &absolute_index) == NULL)
	{
		return false;
	}

	if (distance_squared3d(&g_frame_data_prev->objects[absolute_index].node_matrices[node_index].position, &g_frame_data_curr->objects[absolute_index].node_matrices[node_index].position) < k_interpolation_distance_squared_threshold)
	{
		interpolate_matrix4x3(&g_frame_data_prev->objects[absolute_index].node_matrices[node_index], &g_frame_data_curr->objects[absolute_index].node_matrices[node_index], g_interpolation_delta, out_matrix);
	}
	else
	{
		*out_matrix = g_frame_data_curr->objects[absolute_index].node_matrices[node_index];
	}

	return true;
}

bool halo_frame_interpolator_get_object_origin(long object_index, real_point3d *out_origin)
{
	long absolute_index;
	bool result = false;
	if (try_get_object_for_interpolation(object_index, &absolute_index))
	{
		if (distance_squared3d(&g_frame_data_prev->objects[absolute_index].position, &g_frame_data_curr->objects[absolute_index].position) < k_interpolation_distance_squared_threshold)
		{
			result = true;
			points_interpolate(&g_frame_data_prev->objects[absolute_index].position, &g_frame_data_curr->objects[absolute_index].position, g_interpolation_delta, out_origin);
		}
	}
	return result;
}

bool halo_frame_interpolator_get_object_center(long object_index, real_point3d *out_center)
{
	long absolute_index;
	bool result = false;
	if (try_get_object_for_interpolation(object_index, &absolute_index))
	{
		if (distance_squared3d(&g_frame_data_prev->objects[absolute_index].center, &g_frame_data_curr->objects[absolute_index].center) < k_interpolation_distance_squared_threshold)
		{
			result = true;
			points_interpolate(&g_frame_data_prev->objects[absolute_index].center, &g_frame_data_curr->objects[absolute_index].center, g_interpolation_delta, out_center);
		}
	}
	return result;
}

bool halo_frame_interpolator_get_object_bounding_sphere_center(long object_index, real_point3d *out_center)
{
	long absolute_index;
	bool result = false;
	if (try_get_object_for_interpolation(object_index, &absolute_index))
	{
		if (distance_squared3d(&g_frame_data_prev->objects[absolute_index].bounding_sphere_center, &g_frame_data_curr->objects[absolute_index].bounding_sphere_center) < k_interpolation_distance_squared_threshold)
		{
			result = true;
			points_interpolate(&g_frame_data_prev->objects[absolute_index].bounding_sphere_center, &g_frame_data_curr->objects[absolute_index].bounding_sphere_center, g_interpolation_delta, out_center);
		}
	}
	return result;
}

bool halo_frame_interpolator_get_object_matrix(long object_index, real_matrix4x3 *out_matrix)
{
	long absolute_index;
	bool can_interpolate = false;
	if (try_get_object_for_interpolation(object_index, &absolute_index) == NULL)
	{
		return false;
	}

	s_object_interpolation_data const *curr = &g_frame_data_curr->objects[absolute_index];
	s_object_interpolation_data const *prev = &g_frame_data_prev->objects[absolute_index];
	if (distance_squared3d(&prev->position, &curr->position) < k_interpolation_distance_squared_threshold)
	{
		can_interpolate = true;
	}

	real_matrix4x3 curr_matrix;
	matrix4x3_from_point_and_vectors(&curr_matrix, &curr->position, &curr->forward, &curr->up);

	if (can_interpolate)
	{
		real_matrix4x3 prev_matrix;
		matrix4x3_from_point_and_vectors(&prev_matrix, &prev->position, &prev->forward, &prev->up);
		interpolate_matrix4x3(&prev_matrix, &curr_matrix, g_interpolation_delta, out_matrix);
	}
	else
	{
		*out_matrix = curr_matrix;
	}

	return can_interpolate;
}

bool halo_frame_interpolator_get_first_person_weapon_node_matrices(
	long local_player_index,
	long weapon_object_index,
	long slot,
	real_matrix4x3 const **out_node_matrices,
	long *out_node_count)
{
	if (g_interpolation_enabled && !cinematic_in_progress())
	{
		match_assert(THIS_FILE, 595, !g_update_in_progress);

		if (g_frame_data_curr->valid && g_frame_data_prev->valid && local_player_index != NONE)
		{
			long weapon_index = g_frame_data_curr->first_person_weapons[local_player_index][slot].weapon_object_index;
			if (weapon_index == weapon_object_index &&
				weapon_index == g_frame_data_prev->first_person_weapons[local_player_index][slot].weapon_object_index)
			{
				long nodes_count = g_frame_data_curr->first_person_weapons[local_player_index][slot].nodes_count;
				if (nodes_count != 0 &&
					nodes_count == g_frame_data_prev->first_person_weapons[local_player_index][slot].nodes_count)
				{
					*out_node_matrices = g_frame_data_intermediate->first_person_weapons[local_player_index][slot].node_matrices;
					for (long i = 0; i < nodes_count; i++)
					{
						interpolate_matrix4x3(
							&g_frame_data_prev->first_person_weapons[local_player_index][slot].node_matrices[i],
							&g_frame_data_curr->first_person_weapons[local_player_index][slot].node_matrices[i],
							g_interpolation_delta,
							const_cast<real_matrix4x3 *>(&(*out_node_matrices)[i]));
					}
					*out_node_count = nodes_count;
					return true;
				}
			}
		}
	}

	return false;
}

void halo_frame_interpolator_set_position(long user_index, long position_index, real_point3d const *position)
{
	match_assert(THIS_FILE, 631, position_index >= 0 && position_index < S3D_INTERPOLATION_POSITIONS_COUNT);
	match_assert(THIS_FILE, 632, user_index >= 0 && user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (g_frame_data_storage != NULL && g_update_in_progress)
	{
		s_position_interpolation_data *data = &g_frame_data_curr->positions[user_index][position_index];
		matrix4x3_identity(&data->matrix);
		data->matrix.position = *position;
		data->valid = true;
	}
}

bool halo_frame_interpolator_get_position(long user_index, long position_index, real_point3d *out_position)
{
	match_assert(THIS_FILE, 647, position_index >= 0 && position_index < S3D_INTERPOLATION_POSITIONS_COUNT);
	match_assert(THIS_FILE, 648, user_index >= 0 && user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (g_frame_data_storage != NULL)
	{
		s_position_interpolation_data const *prev = &g_frame_data_prev->positions[user_index][position_index];
		s_position_interpolation_data const *curr = &g_frame_data_curr->positions[user_index][position_index];
		if (prev->valid == curr->valid &&
			curr->valid &&
			g_interpolation_enabled &&
			!cinematic_in_progress() &&
			!g_update_in_progress)
		{
			points_interpolate(&prev->matrix.position, &curr->matrix.position, g_interpolation_delta, out_position);
			return true;
		}
	}

	return false;
}

void halo_frame_interpolator_set_position(long user_index, long position_index, real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 681, position_index >= 0 && position_index < S3D_INTERPOLATION_POSITIONS_COUNT);
	match_assert(THIS_FILE, 682, user_index >= 0 && user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (g_frame_data_storage != NULL && g_update_in_progress)
	{
		g_frame_data_curr->positions[user_index][position_index].matrix = *matrix;
		g_frame_data_curr->positions[user_index][position_index].valid = true;
	}
}

bool halo_frame_interpolator_get_position(long user_index, long position_index, real_matrix4x3 *out_matrix)
{
	match_assert(THIS_FILE, 694, position_index >= 0 && position_index < S3D_INTERPOLATION_POSITIONS_COUNT);
	match_assert(THIS_FILE, 695, user_index >= 0 && user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (g_frame_data_storage != NULL)
	{
		s_position_interpolation_data const *prev = &g_frame_data_prev->positions[user_index][position_index];
		s_position_interpolation_data const *curr = &g_frame_data_curr->positions[user_index][position_index];
		if (prev->valid == curr->valid &&
			curr->valid &&
			g_interpolation_enabled &&
			!cinematic_in_progress() &&
			!g_update_in_progress)
		{
			interpolate_matrix4x3(&prev->matrix, &curr->matrix, g_interpolation_delta, out_matrix);
			return true;
		}
	}

	return false;
}

static void clear_frame_data(s_frame_data *frame_data)
{
	frame_data->valid = false;
	for (long player = 0; player < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; player++)
	{
		for (long slot = 0; slot < S3D_INTERPOLATION_FIRST_PERSON_WEAPON_SLOT_COUNT; slot++)
		{
			frame_data->first_person_weapons[player][slot].weapon_object_index = NONE;
			frame_data->first_person_weapons[player][slot].nodes_count = 0;
		}
		csmemset(frame_data->positions, 0, sizeof(frame_data->positions));
	}
}

static void interpolate_matrix4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, real t, real_matrix4x3 *result)
{
	real_quaternion qa;
	real_quaternion qb;
	real_quaternion qr;

	matrix4x3_rotation_to_quaternion(a, &qa);
	matrix4x3_rotation_to_quaternion(b, &qb);
	quaternions_interpolate_and_normalize(&qa, &qb, t, &qr);
	matrix4x3_rotation_from_quaternion(result, &qr);
	scalars_interpolate(a->scale, b->scale, t, &result->scale);
	points_interpolate(&a->position, &b->position, t, &result->position);
}

static void *try_get_object_for_interpolation(long object_index, long *out_absolute_index)
{
	if (!g_interpolation_enabled)
	{
		*out_absolute_index = NONE;
		return NULL;
	}

	*out_absolute_index = NONE;
	if (cinematic_in_progress())
	{
		return NULL;
	}

	match_assert(THIS_FILE, 404, object_index != NONE);

	if (g_update_in_progress || !g_frame_data_curr->valid || !g_frame_data_prev->valid)
	{
		return NULL;
	}

	long absolute_index = (unsigned short)object_index;
	if (absolute_index >= k_maximum_number_of_objects || g_objects_skipped_this_frame.test(absolute_index))
	{
		return NULL;
	}

	*out_absolute_index = absolute_index;
	if (g_frame_data_prev->objects[absolute_index].object_index != object_index ||
		g_frame_data_curr->objects[absolute_index].object_index != object_index)
	{
		return NULL;
	}

	return object_try_and_get_and_verify_type(object_index, (unsigned long)NONE);
}
