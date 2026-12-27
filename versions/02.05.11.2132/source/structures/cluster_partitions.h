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

void cluster_partition_new(cluster_partition *partition, char const *name);
void cluster_partition_make_valid(cluster_partition *partition);
void cluster_partition_make_invalid(cluster_partition *partition);
void cluster_partition_delete(cluster_partition *partition);
void cluster_partition_reconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference, real_point3d const *position, real radius, location const *location);
void cluster_partition_disconnect(cluster_partition *partition, long datum_index, long *first_cluster_reference);
long cluster_partition_get_first_datum(cluster_partition const *partition, long *reference_index, short cluster_index);
long cluster_partition_get_next_datum(cluster_partition const *partition, long *reference_index);
long cluster_partition_get_first_cluster(cluster_partition const *partition, long *reference_index, long first_cluster_reference);
long cluster_partition_get_next_cluster(cluster_partition const *partition, long *reference_index);
void cluster_partition_copy(cluster_partition *destination, cluster_partition const *source);

#endif // __CLUSTER_PARTITIONS_H__
