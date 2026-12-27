#ifndef __NETWORK_LOCATOR_SERVICE_H__
#define __NETWORK_LOCATOR_SERVICE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void network_locator_service_set_provider_name(char const *provider_name);
void network_locator_service_use_test_port(void);
bool locater_service_successful(void);
bool network_locator_service_initialize(void);
void network_locator_service_dispose(void);

#endif // __NETWORK_LOCATOR_SERVICE_H__
