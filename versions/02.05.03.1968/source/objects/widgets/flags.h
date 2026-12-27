#ifndef __FLAGS_H__
#define __FLAGS_H__
#pragma once

/* ---------- forward declarations */

struct flag_cell_datum;
struct flag_datum;
struct flag_definition;
struct flag_vertex_datum;
struct location;
union real_point3d;
struct render_animation;
struct render_lighting;

/* ---------- prototypes/FLAGS.CPP */

flag_vertex_datum *flag_datum_get_vertex(flag_datum *flag, flag_definition *definition, short x, short y);
flag_cell_datum *flag_datum_get_cell(flag_datum *flag, flag_definition *definition, short x, short y);
void flags_initialize(void);
void flags_initialize_for_new_map(void);
void flags_dispose_from_old_map(void);
void flags_dispose(void);
long flag_new(long flag_definition_index);
void flag_set_attachment_shape(flag_definition *flag_definition, flag_datum *flag);
void flag_set_trailing_shape(flag_definition *flag_definition, flag_datum *flag);
void flag_tesselate_region(flag_definition *flag_definition, flag_datum *flag, short x, short y, short size, short tesselation);
void flag_delete(long flag_index);
void flag_render(long object_index, long flag_index, render_lighting const *lighting, render_animation const *animation);
void flags_update(real dt);
void flag_update(flag_datum *flag, flag_definition *flag_definition, real time);
void flag_update_attachment(flag_datum *flag, flag_definition *flag_definition, location *attachment_location, real_point3d *attachment_points, real_point3d *attachment_force_points, short *attachment_y, short *y_attachments);
void flag_render_proper(flag_datum *flag, flag_definition *flag_definition, render_lighting const *lighting, render_animation const *animation);

#endif // __FLAGS_H__
