#ifndef __NETWORK_LOADING_H__
#define __NETWORK_LOADING_H__
#pragma once

/* ---------- prototypes */

/* No text of the program names these functions, only network_loading.cpp and g_network_loading_initialized: the names are ours. */
void network_loading_initialize(void);
void network_loading_dispose(void);
bool network_loading_initialized(void);
void network_loading_lock(void);
void network_loading_unlock(void);

#endif // __NETWORK_LOADING_H__
