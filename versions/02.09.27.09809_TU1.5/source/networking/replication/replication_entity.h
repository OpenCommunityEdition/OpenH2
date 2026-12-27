#ifndef __REPLICATION_ENTITY_H__
#define __REPLICATION_ENTITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_replication_entity_index_bits = 10,
	k_replication_entity_table_length = 1 << k_replication_entity_index_bits,
	k_replication_entity_seed_bits = 4,
	k_replication_entity_index_encoding_bits = k_replication_entity_index_bits + k_replication_entity_seed_bits
};

enum e_replication_entity_flags
{
	_replication_entity_allocated_flag = 0,
	_replication_entity_marked_for_deletion_flag,
	_replication_entity_local_flag,
	_replication_entity_collection_master_flag,
	_replication_entity_collection_slave_flag,
	k_replication_entity_flags_count
};

/* ---------- macros */

#define ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index) ((entity_index) & (k_replication_entity_table_length - 1))
#define ENTITY_INDEX_TO_SEED(entity_index) (static_cast<unsigned long>(entity_index) >> 28)

/* ---------- forward declarations */

class c_bitstream;

/* ---------- types */

struct s_replication_entity_data
{
	byte flags;
	byte seed;
	word deletion_mask;
	long collection_next_entity_index;
};

/* ---------- prototypes */

void replication_entity_index_encode(c_bitstream *packet, long entity_index);
void replication_entity_index_decode(c_bitstream *packet, long *entity_index);

#endif // __REPLICATION_ENTITY_H__
