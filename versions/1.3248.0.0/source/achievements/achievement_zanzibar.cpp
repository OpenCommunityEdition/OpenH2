#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"

achievement_zanzibar::achievement_zanzibar(void) :
	m_count(0),
	m_triggered(false),
	m_object_index(NONE)
{
}

void achievement_zanzibar::handle_event(s_achievement_event const *event)
{
}
