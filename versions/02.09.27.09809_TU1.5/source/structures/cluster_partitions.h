#ifndef __CLUSTER_PARTITIONS_H__
#define __CLUSTER_PARTITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct s_data_array;

struct cluster_partition
{
	long *cluster_first_data_references;
	s_data_array *data_reference_data;
	s_data_array *cluster_reference_data;
};

/* ---------- forward declarations */

struct location;
union real_point3d;

/* ---------- prototypes */

void cluster_partition_new(cluster_partition *partition, char const *name, long payload_size);
void cluster_partition_make_valid(cluster_partition *partition);
void cluster_partition_make_invalid(cluster_partition *partition);
void cluster_partition_delete(cluster_partition *partition);
void cluster_partition_reconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference, real_point3d const *position, real radius, location const *location, unsigned long const *override_cluster_bitvector, long payload_size, void const *payload, bool *cluster_overflow);
void cluster_partition_update_payload(cluster_partition *partition, long datum_index, long first_cluster_reference, long payload_size, void const *payload);
void cluster_partition_disconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference);
long cluster_partition_get_first_datum_index(cluster_partition const *partition, long *reference_index, short cluster_index);
long cluster_partition_get_next_datum_index(cluster_partition const *partition, long *reference_index);
long cluster_partition_get_first_datum_and_payload(cluster_partition const *partition, long *reference_index, short cluster_index, long payload_size, void const **payload);
long cluster_partition_get_next_datum_and_payload(cluster_partition const *partition, long *reference_index, long payload_size, void const **payload);
long cluster_partition_get_first_cluster(cluster_partition const *partition, long *reference_index, long first_cluster_reference);
long cluster_partition_get_next_cluster(cluster_partition const *partition, long *reference_index);
void cluster_partition_copy(cluster_partition *destination, cluster_partition const *source);

#endif // __CLUSTER_PARTITIONS_H__
