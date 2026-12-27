#ifndef __EDITOR_COLLISION_PLANES_H__
#define __EDITOR_COLLISION_PLANES_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_editor_collision_plane_disabled_bit = 0
};

/* ---------- structures */

/* A horizontal plane of the editor on which objects can be placed where the map has no surface. */
struct s_editor_collision_plane
{
	unsigned long flags;
	real z;
};

/* ---------- prototypes */

void editor_collision_planes_initialize(void);
void editor_collision_planes_dispose(void);
/* The original calls an empty function in the place of each of these. That they belong to the planes is a guess. */
void editor_collision_planes_initialize_for_new_map(void);
void editor_collision_planes_dispose_from_old_map(void);

/* ---------- globals */

extern tag_block editor_collision_planes;

#endif // __EDITOR_COLLISION_PLANES_H__
