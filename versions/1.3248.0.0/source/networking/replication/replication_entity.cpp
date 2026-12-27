#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/replication/replication_entity.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity.cpp"

/* ---------- public code */

void replication_entity_index_encode(c_bitstream *packet, long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	byte seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));

	match_assert(THIS_FILE, 19, packet);
	match_assert(THIS_FILE, 20, entity_index!=NONE);
	match_assert(THIS_FILE, 22, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
	match_assert(THIS_FILE, 23, seed>=0 && seed<(1<<k_replication_entity_seed_bits));

	packet->write_integer("entity-absolute-index", absolute_index, k_replication_entity_index_bits);
	packet->write_integer("entity-seed", seed, k_replication_entity_seed_bits);
}

void replication_entity_index_decode(c_bitstream *packet, long *entity_index)
{
	match_assert(THIS_FILE, 38, packet);
	match_assert(THIS_FILE, 39, entity_index);

	long absolute_index = packet->read_integer("entity-absolute-index", k_replication_entity_index_bits);
	byte seed = static_cast<byte>(packet->read_integer("entity-seed", k_replication_entity_seed_bits));

	*entity_index = absolute_index | (seed << 28);
}
