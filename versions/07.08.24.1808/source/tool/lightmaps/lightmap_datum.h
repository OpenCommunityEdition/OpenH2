#ifndef __LIGHTMAP_DATUM_H__
#define __LIGHTMAP_DATUM_H__
#pragma once

/* ---------- types */

class c_world_proxy;
struct geometry_section;
struct real_matrix4x3;
struct tag_block;

/* ---------- prototypes */

/* Takes the device objects away that would only be in the way of the light. */
void delete_unwanted_device_objects();

void add_structure_to_world_proxy(c_world_proxy *world_proxy);
void add_scenery_object_to_world_proxy(long scenery_object_index, c_world_proxy *world_proxy);
void find_glowy_surfaces_in_section(geometry_section const *section, tag_block const *materials, real_matrix4x3 const *transform, bool checkerboard);
void build_structure_lights();
void build_scenery_object_lights(long scenery_object_index);

#endif // __LIGHTMAP_DATUM_H__
