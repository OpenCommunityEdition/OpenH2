#ifndef __NETWORK_TIME_H__
#define __NETWORK_TIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

unsigned long network_time_get(void);
long network_time_since(unsigned long timestamp);
long network_time_difference_msec(unsigned long timestamp1, unsigned long timestamp2);
void network_time_lock(bool locked);

#endif // __NETWORK_TIME_H__
