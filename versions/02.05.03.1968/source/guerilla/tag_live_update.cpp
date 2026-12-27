/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <map>

/* ---------- structures */

struct s_tag_live_update_datum;

/* ---------- globals */

std::map<long, boost::shared_ptr<s_tag_live_update_datum> > tag_index_live_update_map;
std::map<unsigned int, boost::weak_ptr<s_tag_live_update_datum> > timer_live_update_map;

/* ---------- code */

/* Reconstructed: the linker dropped the functions of this file from guerilla.exe. The two maps are left, and boost::counted_base::use_count, which only
	something that asks a weak_ptr or shared_ptr for its count brings into this object. The name and what the function does are a guess. */
void tag_live_update_timer(unsigned int timer)
{
	std::map<unsigned int, boost::weak_ptr<s_tag_live_update_datum> >::iterator entry = timer_live_update_map.find(timer);

	if (entry != timer_live_update_map.end() && entry->second.expired())
	{
		KillTimer(NULL, timer);
		timer_live_update_map.erase(entry);
	}
}
