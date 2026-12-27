#ifndef __EXCLUSIVITY_H__
#define __EXCLUSIVITY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

bool exclusivity_is_available(void);
bool exclusivity_is_level_path(char const *path);
void exclusivity_test_force_never_available(bool setting);
void exclusivity_test_force_always_available(bool setting);
void exclusivity_test_force_validation_success(bool setting);
void exclusivity_test_force_validation_fail(bool setting);
void exclusivity_test_is_available(void);

#endif // __EXCLUSIVITY_H__
