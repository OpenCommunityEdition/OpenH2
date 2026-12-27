/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/reference_lists.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\structures\\cluster_partitions.cpp"

enum
{
	MAXIMUM_CLUSTERS_PER_DATUM = 64,
	MAXIMUM_DATUM_REFERENCES_PER_MAP = 2048,
	MAXIMUM_CLUSTER_REFERENCES_PER_MAP = 2048
};

/* ---------- prototypes */

static long *cluster_partition_get_first_reference(cluster_partition const *partition, short cluster_index);

/* ---------- public code */

void cluster_partition_new(cluster_partition *partition, char const *name)
{
	char buffer[256];

	partition->cluster_first_data_references = (long *)game_state_malloc(name, "cluster references", MAXIMUM_CLUSTERS_PER_STRUCTURE * sizeof(long));
	sprintf(buffer, "cluster %s", name);
	partition->data_reference_data = reference_list_new(buffer, MAXIMUM_DATUM_REFERENCES_PER_MAP);
	sprintf(buffer, "%s cluster", name);
	partition->cluster_reference_data = reference_list_new(buffer, MAXIMUM_CLUSTER_REFERENCES_PER_MAP);

	if (partition->cluster_first_data_references && partition->cluster_reference_data && partition->data_reference_data)
	{
	}
	else
	{
		error(_error_immediate, "couldn't allocate %s cluster partition globals", name);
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

void cluster_partition_reconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference, real_point3d const *position, real radius, location const *location)
{
	short spanning_cluster_indices[MAXIMUM_CLUSTERS_PER_DATUM];
	short spanning_cluster_count;
	short spanning_cluster_index;

	match_assert(THIS_FILE, 111, partition);
	match_assert(THIS_FILE, 112, first_cluster_reference);
	match_assert(THIS_FILE, 113, *first_cluster_reference==NONE);
	match_assert(THIS_FILE, 114, position);
	match_assert(THIS_FILE, 115, location);

	spanning_cluster_count = structure_clusters_in_sphere(location->cluster_index, position, radius, MAXIMUM_CLUSTERS_PER_DATUM, spanning_cluster_indices);

	if (spanning_cluster_count > MAXIMUM_CLUSTERS_PER_DATUM)
	{
		error(_error_silent, "an object or light spanned %d clusters.", spanning_cluster_count);
		spanning_cluster_count = MAXIMUM_CLUSTERS_PER_DATUM;
	}

	for (spanning_cluster_index = 0; spanning_cluster_index < spanning_cluster_count; spanning_cluster_index++)
	{
		short cluster_index = spanning_cluster_indices[spanning_cluster_index];

		reference_list_add(partition->cluster_reference_data, first_cluster_reference, cluster_index);
		reference_list_add(partition->data_reference_data, cluster_partition_get_first_reference(partition, cluster_index), datum_index);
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

long cluster_partition_get_first_datum(cluster_partition const *partition, long *reference_index, short cluster_index)
{
	*reference_index = *cluster_partition_get_first_reference(partition, cluster_index);

	return reference_list_get_next_datum_index(partition->data_reference_data, reference_index);
}

long cluster_partition_get_next_datum(cluster_partition const *partition, long *reference_index)
{
	return reference_list_get_next_datum_index(partition->data_reference_data, reference_index);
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
	match_assert(THIS_FILE, 214, cluster_index>=0 && cluster_index<global_structure_bsp_get()->clusters.count);

	return &partition->cluster_first_data_references[cluster_index];
}
