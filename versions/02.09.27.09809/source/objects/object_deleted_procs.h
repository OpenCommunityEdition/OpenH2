#ifndef __OBJECT_DELETED_PROCS_H__
#define __OBJECT_DELETED_PROCS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef void (*object_deleted_proc)(long deleted_object_index);

/* ---------- prototypes */

void object_deleted_procs_call(long deleted_object_index);

#endif // __OBJECT_DELETED_PROCS_H__
