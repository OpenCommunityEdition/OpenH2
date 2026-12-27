#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_base.cpp"

/* ---------- public code */

achievement_base::achievement_base(void) :
	m_possible(false),
	m_achieved(false),
	m_multiplayer(false)
{
}

void achievement_base::set_possible(bool possible)
{
	m_possible = possible;
}

void achievement_base::set_multiplayer(bool multiplayer)
{
	m_multiplayer = multiplayer;
}

bool achievement_base::is_possible(void) const
{
	return m_possible;
}

bool achievement_base::is_achieved(void) const
{
	return m_achieved;
}

bool achievement_base::is_multiplayer(void) const
{
	return m_multiplayer;
}

void achievement_base::clear_achieved(void)
{
	m_achieved = false;
}

void achievement_base::achieved(void)
{
	match_assert(THIS_FILE, 44, is_possible());

	if (is_possible())
	{
		m_achieved = true;
	}

	set_possible(false);
}

void achievement_base::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(true);
}
