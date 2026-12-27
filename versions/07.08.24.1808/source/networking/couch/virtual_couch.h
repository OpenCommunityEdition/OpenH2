#ifndef __VIRTUAL_COUCH_H__
#define __VIRTUAL_COUCH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_network_message_gateway;

/* ---------- prototypes */

/* No text names these functions: the names are ours. */
void virtual_couch_initialize(c_network_message_gateway *message_gateway, long unused);
void virtual_couch_dispose(void);
void virtual_couch_update(void);

#endif // __VIRTUAL_COUCH_H__
