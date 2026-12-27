#ifndef __TAG_DEFAULTS_H__
#define __TAG_DEFAULTS_H__
#pragma once

/* ---------- prototypes */

/* handle_missing_tag_proc of the groups that have a default tag: they load it in place of a missing one */
void handle_missing_bitmap(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
void handle_missing_scenery(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
void handle_missing_old_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
void handle_missing_shader(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
void handle_missing_point_physics(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);
void handle_missing_damage_effect(unsigned long parent_group_tag, char const *parent_name, unsigned long load_flags, unsigned long group_tag, char const *name, long *tag_index);

#endif // __TAG_DEFAULTS_H__
