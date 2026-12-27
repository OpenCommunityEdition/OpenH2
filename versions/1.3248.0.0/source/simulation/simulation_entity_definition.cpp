#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/simulation_entity_definition.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_entity_definition.cpp"

/* ---------- public code */

void c_entity_update_encode_helper::skip_component()
{
	match_assert(THIS_FILE, 197, m_bitstream!=NULL);
	match_assert(THIS_FILE, 198, m_current_update_component_index>=m_update_component_first_index);
	match_assert(THIS_FILE, 199, m_current_update_component_index<m_update_component_first_index+m_update_component_count);

	match_assert(THIS_FILE, 202, TEST_BIT(m_update_written_mask, m_current_update_component_index));
	match_assert(THIS_FILE, 203, !TEST_BIT(m_update_skipped_mask, m_current_update_component_index));
	SET_BIT(m_update_skipped_mask, m_current_update_component_index, true);
}
