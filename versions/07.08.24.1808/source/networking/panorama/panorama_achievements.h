#ifndef __PANORAMA_ACHIEVEMENTS_H__
#define __PANORAMA_ACHIEVEMENTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_list.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- types */

/* The achievements that Live knows of the user. The names of the class and its functions are ours. */
class c_panorama_achievements
{
public:
	c_panorama_achievements(void);
	void initialize(void);
	void dispose(void);
	void update(void);
	void start_enumeration(void);
	void cancel(void);
	void clear(void);
	bool enumeration_pending(void) const;
	bool achievement_earned(e_achievement achievement) const;

private:
	void update_replicated_achievements(void);

	s_xlive_achievement_details m_achievements[k_achievement_count];
	s_xlive_overlapped m_overlapped;
	void *m_enumerator;
	bool m_op_pending;
};

/* ---------- prototypes */

c_panorama_achievements *user_interface_controller_get_achievements(void);

#endif // __PANORAMA_ACHIEVEMENTS_H__
