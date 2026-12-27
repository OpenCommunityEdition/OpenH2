/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "tool/geometry/structure_geometry/build_audibility.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\build_audibility.cpp"

#define MAXIMUM_ENCODED_SOUND_DISTANCE 256.0f

/* The highest bit of an encoded sound distance is set if the sound has to go through a portal that blocks it, the others are the distance. */
enum
{
	_encoded_sound_distance_blocked_bit = 7,
	ENCODED_SOUND_DISTANCE_TOO_FAR = 255
};

/* ---------- macros */

#define ENCODE_SOUND_DISTANCE(distance, blocked) \
	((distance) > MAXIMUM_ENCODED_SOUND_DISTANCE ? ENCODED_SOUND_DISTANCE_TOO_FAR : \
	((byte)PIN((distance) * (127.0f / MAXIMUM_ENCODED_SOUND_DISTANCE), 0.0f, 127.0f) | ((blocked) ? FLAG(_encoded_sound_distance_blocked_bit) : 0)))
#define DECODE_SOUND_DISTANCE(encoded_distance) \
	((real)((encoded_distance) & ~FLAG(_encoded_sound_distance_blocked_bit)) * (MAXIMUM_ENCODED_SOUND_DISTANCE / 127.0f))

/* ---------- prototypes */

static real sound_distance_through_portals(structure_bsp *structure, short portal0_index, short portal1_index, short cluster_index);
static real sound_attenuation_through_portals(structure_bsp *structure, short portal0_index, short portal1_index, short cluster_index);
static void sound_distance_traverse(structure_bsp *structure, byte *visited_clusters, short source_cluster_index, short cluster_index, short portal_index, real distance, real attenuation, bool blocked);

/* ---------- public code */

/* finds for each pair of clusters how far a sound has to go through the portals between them */
bool build_sound_passability(structure_bsp *structure)
{
	byte visited_clusters[MAXIMUM_CLUSTERS_PER_STRUCTURE / CHAR_BITS];
	short cluster_index;

	tool_tag_data_resize(THIS_FILE, 33, &structure->sound_cluster_data, structure_bsp_encoded_sound_data_row_offset(structure, structure->clusters.count-1));
	csmemset(structure->sound_cluster_data.address, NONE, structure->sound_cluster_data.size);
	csmemset(visited_clusters, 0, BIT_VECTOR_SIZE_IN_BYTES(structure->clusters.count));

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		short cluster_portal_index;

		BIT_VECTOR_SET_FLAG((unsigned long *)visited_clusters, cluster_index, true);

		for (cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
		{
			short portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, cluster_portal_index, short);
			cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
			short other_cluster_index = portal->cluster_indices[0] == cluster_index ? portal->cluster_indices[1] : portal->cluster_indices[0];
			structure_cluster const *other_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, other_cluster_index, structure_cluster);

			if (other_cluster_index != cluster_index)
			{
				sound_distance_traverse(structure, visited_clusters, cluster_index, other_cluster_index, portal_index, 0.0f, 1.0f, TEST_FLAG(portal->flags, _cluster_portal_ai_deafening_bit));
			}
		}

		BIT_VECTOR_SET_FLAG((unsigned long *)visited_clusters, cluster_index, false);
	}

	return true;
}

/* ---------- private code */

/* a sound that came through a portal into a cluster goes on through its other portals */
static void sound_distance_traverse(structure_bsp *structure, byte *visited_clusters, short source_cluster_index, short cluster_index, short portal_index, real distance, real attenuation, bool blocked)
{
	real sound_distance = distance / attenuation;
	byte encoded_distance = ENCODE_SOUND_DISTANCE(sound_distance, blocked);
	short row_index = MIN(source_cluster_index, cluster_index);
	short column_index = MAX(source_cluster_index, cluster_index);
	byte old_encoded_distance = *structure_bsp_get_cluster_encoded_sound_data(structure, row_index, column_index);
	real old_sound_distance = DECODE_SOUND_DISTANCE(old_encoded_distance);
	bool old_blocked = TEST_FLAG(old_encoded_distance, _encoded_sound_distance_blocked_bit);

	BIT_VECTOR_SET_FLAG((unsigned long *)visited_clusters, cluster_index, true);

	if (encoded_distance != ENCODED_SOUND_DISTANCE_TOO_FAR && (DECODE_SOUND_DISTANCE(encoded_distance) <= old_sound_distance || (!blocked && old_blocked)))
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		real new_sound_distance = MIN(sound_distance, old_sound_distance);
		bool new_blocked = MIN(blocked, old_blocked);
		short cluster_portal_index;

		*structure_bsp_get_cluster_encoded_sound_data(structure, row_index, column_index) = ENCODE_SOUND_DISTANCE(new_sound_distance, new_blocked);

		for (cluster_portal_index = 0; cluster_portal_index < cluster->portal_indices.count; cluster_portal_index++)
		{
			short other_portal_index = *TAG_BLOCK_GET_ELEMENT(&cluster->portal_indices, cluster_portal_index, short);
			cluster_portal const *other_portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, other_portal_index, cluster_portal);
			short other_cluster_index = other_portal->cluster_indices[0] == cluster_index ? other_portal->cluster_indices[1] : other_portal->cluster_indices[0];

			if (!BIT_VECTOR_TEST_FLAG((unsigned long *)visited_clusters, other_cluster_index))
			{
				structure_cluster const *other_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, other_cluster_index, structure_cluster);

				sound_distance_traverse(structure, visited_clusters, source_cluster_index, other_cluster_index, other_portal_index,
					distance + sound_distance_through_portals(structure, portal_index, other_portal_index, cluster_index),
					attenuation * sound_attenuation_through_portals(structure, portal_index, other_portal_index, cluster_index),
					new_blocked || TEST_FLAG(other_portal->flags, _cluster_portal_ai_deafening_bit));
			}
		}
	}

	BIT_VECTOR_SET_FLAG((unsigned long *)visited_clusters, cluster_index, false);
}

static real sound_distance_through_portals(structure_bsp *structure, short portal0_index, short portal1_index, short cluster_index)
{
	cluster_portal const *portal0 = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal0_index, cluster_portal);
	cluster_portal const *portal1 = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal1_index, cluster_portal);

	return distance3d(&portal0->centroid, &portal1->centroid);
}

static real sound_attenuation_through_portals(structure_bsp *structure, short portal0_index, short portal1_index, short cluster_index)
{
	cluster_portal const *portal0 = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal0_index, cluster_portal);
	cluster_portal const *portal1 = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal1_index, cluster_portal);
	real_vector3d normal0 = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal0->plane_index, real_plane3d)->n;
	real_vector3d normal1 = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal1->plane_index, real_plane3d)->n;
	real_vector3d direction;

	if (portal0->cluster_indices[1] == cluster_index)
	{
		negate_vector3d(&normal0, &normal0);
	}
	if (portal1->cluster_indices[1] == cluster_index)
	{
		negate_vector3d(&normal1, &normal1);
	}

	vector_from_points3d(&portal0->centroid, &portal1->centroid, &direction);
	normalize3d(&direction);

	return (real)(0.4f + 0.3f - fabs(dot_product3d(&direction, &normal0)) * (dot_product3d(&normal1, &normal0) * 0.3f));
}
