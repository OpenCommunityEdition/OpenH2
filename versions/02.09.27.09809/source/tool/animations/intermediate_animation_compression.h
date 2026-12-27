#ifndef __INTERMEDIATE_ANIMATION_COMPRESSION_H__
#define __INTERMEDIATE_ANIMATION_COMPRESSION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- types */

struct animation;
struct intermediate_node;
class intermediate_animation;
class intermediate_animation_actor;
class intermediate_animation_keyframe_tolerance;

/* ---------- prototypes/INTERMEDIATE_ANIMATION_COMPRESSION.CPP */

bool intermediate_animation__frame_compressed_data(animation *animation, intermediate_animation_actor const *actor);
bool intermediate_animation_actor__compress(char *name, long model_index, array_template<intermediate_node> const *nodes, bool has_secondary_nodes, array_template<intermediate_node> const *secondary_nodes, intermediate_animation *animation, intermediate_animation_actor *actor, bool compress, intermediate_animation_keyframe_tolerance const *tolerance);

#endif // __INTERMEDIATE_ANIMATION_COMPRESSION_H__
