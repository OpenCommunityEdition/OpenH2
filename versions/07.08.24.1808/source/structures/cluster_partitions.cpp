/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "objects/reference_lists.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"

/* ---------- constants */

#define THIS_FILE "..\\structures\\cluster_partitions.cpp"

enum
{
	MAXIMUM_CLUSTERS_PER_DATUM = 256,
	MAXIMUM_DATUM_REFERENCES_PER_MAP = 2048,
	MAXIMUM_CLUSTER_REFERENCES_PER_MAP = 2048
};

/* ---------- prototypes */

static long *cluster_partition_get_first_reference(cluster_partition const *partition, short cluster_index);

/* ---------- public code */

void cluster_partition_new(cluster_partition *partition, char const *name, long payload_size)
{
	char buffer[256];

	partition->cluster_first_data_references = (long *)game_state_malloc(name, "cluster references", MAXIMUM_CLUSTERS_PER_STRUCTURE * sizeof(long));
	partition->data_reference_data = reference_list_new(csnzprintf(buffer, sizeof(buffer), sizeof(buffer), "cluster %s", name), payload_size, MAXIMUM_DATUM_REFERENCES_PER_MAP);
	partition->cluster_reference_data = reference_list_new(csnzprintf(buffer, sizeof(buffer), sizeof(buffer), "%s cluster", name), 0, MAXIMUM_CLUSTER_REFERENCES_PER_MAP);

	if (partition->cluster_first_data_references && partition->cluster_reference_data && partition->data_reference_data)
	{
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2637).c_str(), c_string_converter(name).get_wide()); /* couldn't allocate %s cluster partition globals */
#else
		error(_error_log, "couldn't allocate %s cluster partition globals", name);
#endif
		match_halt(THIS_FILE, 56);
	}
}

void cluster_partition_make_valid(cluster_partition *partition)
{
	csmemset(partition->cluster_first_data_references, NONE, MAXIMUM_CLUSTERS_PER_STRUCTURE * sizeof(long));
	data_make_valid(partition->cluster_reference_data);
	data_make_valid(partition->data_reference_data);
}

void cluster_partition_make_invalid(cluster_partition *partition)
{
	if (partition->cluster_reference_data->valid)
	{
		data_make_invalid(partition->cluster_reference_data);
	}

	if (partition->data_reference_data->valid)
	{
		data_make_invalid(partition->data_reference_data);
	}
}

void cluster_partition_delete(cluster_partition *partition)
{
	if (partition->cluster_first_data_references != NULL)
	{
		partition->cluster_first_data_references = NULL;
	}

	if (partition->cluster_reference_data != NULL)
	{
		partition->cluster_reference_data = NULL;
	}

	if (partition->data_reference_data != NULL)
	{
		partition->data_reference_data = NULL;
	}
}

void cluster_partition_reconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference, real_point3d const *position, real radius, location const *location, unsigned long const *override_cluster_bitvector, long payload_size, void const *payload, bool *cluster_overflow)
{
	short spanning_cluster_indices[MAXIMUM_CLUSTERS_PER_DATUM];
	short actual_cluster_count;
	short cluster_index_count;
	short cluster_index_index;

	match_assert(THIS_FILE, 122, partition);
	match_assert(THIS_FILE, 123, first_cluster_reference);
	match_assert(THIS_FILE, 124, *first_cluster_reference==NONE);
	match_assert(THIS_FILE, 125, cluster_overflow);

	if (override_cluster_bitvector != NULL)
	{
		cluster_index_count = structure_clusters_in_bitvector(override_cluster_bitvector, MAXIMUM_CLUSTERS_PER_DATUM, spanning_cluster_indices, &actual_cluster_count);
	}
	else
	{
		match_assert(THIS_FILE, 133, position);
		match_assert(THIS_FILE, 134, location);

		cluster_index_count = structure_clusters_in_sphere(location->cluster_index, position, radius, MAXIMUM_CLUSTERS_PER_DATUM, spanning_cluster_indices, &actual_cluster_count);
	}

	match_assert(THIS_FILE, 140, cluster_index_count>=0 && cluster_index_count<=MAXIMUM_CLUSTERS_PER_DATUM);

	*cluster_overflow = actual_cluster_count > cluster_index_count;

	for (cluster_index_index = 0; cluster_index_index < cluster_index_count; cluster_index_index++)
	{
		short cluster_index = spanning_cluster_indices[cluster_index_index];

		reference_list_add(partition->cluster_reference_data, first_cluster_reference, cluster_index, 0, NULL);
		reference_list_add(partition->data_reference_data, cluster_partition_get_first_reference(partition, cluster_index), datum_index, payload_size, payload);
	}
}

void cluster_partition_update_payload(cluster_partition *partition, long datum_index, long first_cluster_reference, long payload_size, void const *payload)
{
	long reference_index;

	match_assert(THIS_FILE, 166, partition);
	match_assert(THIS_FILE, 167, payload_size>0);
	match_assert(THIS_FILE, 168, payload);

	reference_index = first_cluster_reference;
	while (reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(partition->cluster_reference_data, reference_index);
		short cluster_index = (short)reference->datum_index;

		reference_list_update_payload(partition->data_reference_data, cluster_partition_get_first_reference(partition, cluster_index), datum_index, payload_size, payload);
		reference_index = reference->next_reference_index;
	}
}

void cluster_partition_disconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference)
{
	long reference_index = *first_cluster_reference;

	while (reference_index != NONE)
	{
		data_reference *reference = (data_reference *)datum_get(partition->cluster_reference_data, reference_index);
		short cluster_index = (short)reference->datum_index;
		long next_reference_index = reference->next_reference_index;

		datum_delete(partition->cluster_reference_data, reference_index);
		reference_list_remove(partition->data_reference_data, cluster_partition_get_first_reference(partition, cluster_index), datum_index);
		reference_index = next_reference_index;
	}

	*first_cluster_reference = NONE;
}

long cluster_partition_get_first_datum_index(cluster_partition const *partition, long *reference_index, short cluster_index)
{
	*reference_index = *cluster_partition_get_first_reference(partition, cluster_index);

	return reference_list_get_next_datum_index(partition->data_reference_data, reference_index);
}

long cluster_partition_get_next_datum_index(cluster_partition const *partition, long *reference_index)
{
	return reference_list_get_next_datum_index(partition->data_reference_data, reference_index);
}

long cluster_partition_get_first_datum_and_payload(cluster_partition const *partition, long *reference_index, short cluster_index, long payload_size, void const **payload)
{
	*reference_index = *cluster_partition_get_first_reference(partition, cluster_index);

	return reference_list_get_next_datum_and_payload(partition->data_reference_data, reference_index, payload_size, payload);
}

long cluster_partition_get_next_datum_and_payload(cluster_partition const *partition, long *reference_index, long payload_size, void const **payload)
{
	return reference_list_get_next_datum_and_payload(partition->data_reference_data, reference_index, payload_size, payload);
}

long cluster_partition_get_first_cluster(cluster_partition const *partition, long *reference_index, long first_cluster_reference)
{
	*reference_index = first_cluster_reference;
	return reference_list_get_next_datum_index(partition->cluster_reference_data, reference_index);
}

long cluster_partition_get_next_cluster(cluster_partition const *partition, long *reference_index)
{
	return reference_list_get_next_datum_index(partition->cluster_reference_data, reference_index);
}

void cluster_partition_copy(cluster_partition *destination, cluster_partition const *source)
{
	csmemcpy(destination->cluster_first_data_references, source->cluster_first_data_references, global_structure_bsp_get()->clusters.count * sizeof(long));
	reference_list_copy(destination->cluster_reference_data, source->cluster_reference_data);
	reference_list_copy(destination->data_reference_data, source->data_reference_data);
}

/* ---------- private code */

static long *cluster_partition_get_first_reference(cluster_partition const *partition, short cluster_index)
{
	match_assert(THIS_FILE, 284, cluster_index>=0 && cluster_index<global_structure_bsp_get()->clusters.count);

	return &partition->cluster_first_data_references[cluster_index];
}

