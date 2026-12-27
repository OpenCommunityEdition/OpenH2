/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/simulation_entity_definition.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\simulation\\simulation_entity_definition.cpp"

/* ---------- public code */

bool c_entity_update_encode_helper::make_room_for_update(c_bitstream *bitstream, long required_leave_space_bits, long update_component_first_index, long update_component_count, unsigned long update_mask)
{
	match_assert(THIS_FILE, 24, bitstream);
	match_assert(THIS_FILE, 25, required_leave_space_bits>=0);
	match_assert(THIS_FILE, 26, update_component_first_index>=0);
	match_assert(THIS_FILE, 27, update_component_count>0);
	match_assert(THIS_FILE, 28, update_component_first_index+update_component_count<=k_simulation_entity_maximum_update_flag_count);
	match_assert(THIS_FILE, 29, (update_mask & ~(MASK(update_component_count) << update_component_first_index))==0);

	match_assert(THIS_FILE, 31, m_bitstream==NULL);
	m_bitstream = bitstream;
	m_update_component_first_index = update_component_first_index;
	m_update_component_count = update_component_count;
	m_update_mask = update_mask;
	m_required_leave_space_bits = required_leave_space_bits;
	m_current_leave_space_bits = m_required_leave_space_bits + update_component_count;
	m_update_considered_mask = 0;
	m_update_written_mask = 0;
	m_update_skipped_mask = 0;
	m_update_overflowed_mask = 0;
	m_current_update_component_index = NONE;
	m_current_update_component_name = NULL;
	m_able_to_write_update = m_bitstream->get_space_left_in_bits() >= m_current_leave_space_bits;

	return m_able_to_write_update;
}

void c_entity_update_encode_helper::finish_update(unsigned long *update_mask_written)
{
	match_assert(THIS_FILE, 61, m_bitstream!=NULL);
	match_assert(THIS_FILE, 62, m_current_update_component_index==NONE);
	match_assert(THIS_FILE, 63, m_able_to_write_update);

	match_assert(THIS_FILE, 65, update_mask_written);

	match_assert(THIS_FILE, 68, m_current_leave_space_bits>=m_required_leave_space_bits);
	match_assert(THIS_FILE, 69, m_bitstream->get_space_left_in_bits()>=m_current_leave_space_bits);

	match_assert(THIS_FILE, 73, (m_update_written_mask|m_update_skipped_mask|m_update_overflowed_mask)==m_update_mask);

	match_assert(THIS_FILE, 77, (*update_mask_written & m_update_written_mask) == 0);
	match_assert(THIS_FILE, 78, (*update_mask_written & (MASK(m_update_component_count) << m_update_component_first_index)) == 0);
	*update_mask_written |= m_update_written_mask;
}

bool c_entity_update_encode_helper::write_component_header(long update_component_index, char const *update_component_name)
{
	bool write_component = false;

	match_assert(THIS_FILE, 93, m_bitstream!=NULL);
	match_assert(THIS_FILE, 94, m_current_update_component_index==NONE);

	match_assert(THIS_FILE, 96, update_component_index>=m_update_component_first_index);
	match_assert(THIS_FILE, 97, update_component_index<m_update_component_first_index+m_update_component_count);

	match_assert(THIS_FILE, 104, m_bitstream->get_space_left_in_bits()>=m_current_leave_space_bits);

	m_current_update_component_index = update_component_index;
	m_current_update_component_name = update_component_name;

	match_assert(THIS_FILE, 110, !TEST_BIT(m_update_considered_mask, m_current_update_component_index));
	SET_BIT(m_update_considered_mask, m_current_update_component_index, true);

	m_bitstream->push_position();

	if (TEST_BIT(m_update_mask, m_current_update_component_index))
	{
		m_bitstream->write_bool(m_current_update_component_name, true);
		SET_BIT(m_update_written_mask, m_current_update_component_index, true);
		write_component = true;
	}

	return write_component;
}

void c_entity_update_encode_helper::finish_component()
{
	bool undo_component = false;

	match_assert(THIS_FILE, 133, m_bitstream!=NULL);
	match_assert(THIS_FILE, 134, m_current_update_component_index>=m_update_component_first_index);
	match_assert(THIS_FILE, 135, m_current_update_component_index<m_update_component_first_index+m_update_component_count);

	if (TEST_BIT(m_update_written_mask, m_current_update_component_index))
	{
		if (TEST_BIT(m_update_skipped_mask, m_current_update_component_index))
		{
			undo_component = true;
		}
		else if (m_bitstream->get_space_left_in_bits() < m_current_leave_space_bits)
		{
			SET_BIT(m_update_overflowed_mask, m_current_update_component_index, true);
			undo_component = true;
		}
	}

	if (undo_component)
	{
		SET_BIT(m_update_written_mask, m_current_update_component_index, false);
		m_bitstream->pop_position(true);
	}
	else
	{
		m_bitstream->pop_position(false);
	}

	if (!TEST_BIT(m_update_written_mask, m_current_update_component_index))
	{
		m_bitstream->write_bool(m_current_update_component_name, false);
	}

	m_current_leave_space_bits--;
	match_assert(THIS_FILE, 177, m_current_leave_space_bits>=m_required_leave_space_bits);

	match_assert(THIS_FILE, 180, m_bitstream->get_space_left_in_bits()>=m_current_leave_space_bits);

	m_current_update_component_index = NONE;
	m_current_update_component_name = NULL;
}

void c_entity_update_encode_helper::skip_component()
{
	match_assert(THIS_FILE, 194, m_bitstream!=NULL);
	match_assert(THIS_FILE, 195, m_current_update_component_index>=m_update_component_first_index);
	match_assert(THIS_FILE, 196, m_current_update_component_index<m_update_component_first_index+m_update_component_count);

	match_assert(THIS_FILE, 199, TEST_BIT(m_update_written_mask, m_current_update_component_index));
	match_assert(THIS_FILE, 200, !TEST_BIT(m_update_skipped_mask, m_current_update_component_index));
	SET_BIT(m_update_skipped_mask, m_current_update_component_index, true);
}
