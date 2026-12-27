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
