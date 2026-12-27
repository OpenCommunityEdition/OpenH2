#ifndef __LIGHTNING_H__
#define __LIGHTNING_H__
#pragma once

/* ---------- forward declarations */

struct render_animation;
struct render_lighting;

/* ---------- prototypes/LIGHTNING.CPP */

void lightnings_initialize(void);
void lightnings_dispose(void);
void lightnings_initialize_for_new_map(void);
void lightnings_dispose_from_old_map(void);
long lightning_new(long definition_index);
void lightning_delete(long lightning_index);
void lightning_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation);
void lightning_render(long object_index, long widget_index);

#endif // __LIGHTNING_H__
