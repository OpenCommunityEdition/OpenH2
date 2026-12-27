#ifndef __SHADER_VALIDATION_H__
#define __SHADER_VALIDATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

bool shader_validate(long shader_index);
bool shader_template_validate(long shader_template_index);
bool shader_light_response_validate(long light_response_index);
bool shader_pass_validate(long shader_pass_index);

#endif // __SHADER_VALIDATION_H__
