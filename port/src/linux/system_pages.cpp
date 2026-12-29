/* ---------- headers */

#include "xbox/physical_pages.h"
#include <stddef.h>

/* ---------- public code */

void *system_mapping_allocate(unsigned int size)
{
	return physical_pages_allocate(NULL, size, true);
}
