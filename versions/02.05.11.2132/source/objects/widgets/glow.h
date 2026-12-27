#ifndef __GLOW_H__
#define __GLOW_H__
#pragma once

/* ---------- forward declarations */

struct render_animation;
struct render_lighting;

/* ---------- prototypes/GLOW.CPP */

void glow_initialize(void);
void glow_dispose(void);
void glow_initialize_for_new_map(void);
void glow_dispose_from_old_map(void);
long glow_new(long glow_definition_index);
void glow_delete(long glow_index);
void glow_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation);
void glow_render(long object_index, long widget_index);

#endif // __GLOW_H__
