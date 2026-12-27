#ifndef __HS_FUNCTION_H__
#define __HS_FUNCTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct hs_function_definition;

/* ---------- globals */

extern hs_function_definition const *hs_function_table[];
extern long const hs_function_table_count;

#endif // __HS_FUNCTION_H__
