#ifndef __OBJECT_TYPES_H__
#define __OBJECT_TYPES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_object_type
{
	_object_type_none = NONE,
	_object_type_first = 0,
	_object_type_biped = _object_type_first,
	_object_type_vehicle,
	_object_type_weapon,
	_object_type_equipment,
	_object_type_garbage,
	_object_type_projectile,
	_object_type_scenery,
	_object_type_machine,
	_object_type_control,
	_object_type_light_fixture,
	_object_type_sound_scenery,
	_object_type_crate,
	_object_type_creature,
	NUMBER_OF_OBJECT_TYPES,
	k_object_types_count = NUMBER_OF_OBJECT_TYPES
};

enum
{
	MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS = 16
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;
struct real_matrix4x3;
struct real_orientation;
struct s_scenario_object;
#ifdef TAG_BUILD
struct enum_definition;
struct tag_block_definition;
#endif
union real_point3d;
union real_vector3d;

/* ---------- types */

typedef void (*object_type_place_function)(long object_index, s_scenario_object *scenario_object);

/* An object is made of parts, such as object, unit and biped, and each of them has a definition. */
struct object_type_definition
{
	char const *name;
	unsigned long group_tag;
	short game_datum_size;
	short placement_tag_block_offset;
	short palette_tag_block_offset;
	short placement_tag_block_element_size;

	void (*initialize)(void);
	void (*dispose)(void);
	void (*initialize_for_new_map)(void);
	void (*dispose_from_old_map)(void);
	void (*datum_initialize_for_new_structure_bsp)(long object_index);
	void (*datum_dispose_from_old_structure_bsp)(long object_index);
	void (*datum_adjust_placement)(object_placement_data *data);
	bool (*datum_new)(long object_index, object_placement_data *data, bool *out_of_memory);
	object_type_place_function datum_place;
	void (*datum_unplace)(long object_index);
	void (*datum_create_children)(long object_index);
	void (*datum_delete)(long object_index);
	bool (*datum_update)(long object_index);
	void (*datum_move)(long object_index);
	bool (*datum_compute_activation)(long object_index, unsigned long const *cluster_activation, bool *out_active);
	bool (*datum_compute_function_value)(long object_index, string_id function, real *value, bool *active);
	void (*datum_attach_simulation_entity)(long object_index);
	void (*datum_detach_simulation_entity)(long object_index);
	void (*handle_deleted_object)(long object_index, long deleted_object_index);
	void (*handle_deleted_player)(long object_index, long deleted_player_index);
	void (*handle_region_destroyed)(long object_index, short region_index, unsigned long damage_region_flags);
	bool (*handle_parent_destroyed)(long object_index);
	void (*datum_fix_transform)(long object_index, real_point3d *position, real_vector3d *forward, real_vector3d *up);
	void (*datum_preprocess_node_orientations)(long object_index, c_static_flags<255> const *node_mask, long node_orientation_count, real_orientation *node_orientations);
	void (*datum_preprocess_root_node_matrix)(long object_index, real_matrix4x3 *node_matrix);
	void (*datum_postprocess_node_matrices)(long object_index, long node_matrices_count, real_matrix4x3 *node_matrices);
	void (*reset)(long object_index);
	void (*notify_impulse_sound)(long object_index, long sound_definition_index, long impulse_sound_index);
	void (*render_debug)(long object_index);

#ifdef TAG_BUILD
	tag_block_definition *placement_tag_block_definition;
	tag_block_definition *palette_tag_block_definition;
	enum_definition const *export_functions;
#endif

	object_type_definition *part_definitions[MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS];
	object_type_definition *next;
};

/* ---------- globals */

extern object_type_definition *object_type_definitions[NUMBER_OF_OBJECT_TYPES];
extern object_type_definition *first_object_type_definition;
extern long debug_object_index;
extern long debug_objects_type_mask;
extern bool debug_objects_player_only;

#ifdef TAG_BUILD
extern enum_definition object_export_functions;
extern enum_definition unit_export_functions;
extern enum_definition biped_export_functions;
extern enum_definition vehicle_export_functions;
extern enum_definition weapon_export_functions;
extern enum_definition projectile_export_functions;
extern enum_definition device_export_functions;
extern enum_definition crate_export_functions;
#endif

/* ---------- prototypes */

object_type_definition *object_type_definition_get(e_object_type object_type);
char const *object_type_get_name(e_object_type object_type);
void object_type_get_placement_tag_block(e_object_type object_type, long *tag_block_offset, long *tag_block_element_size);
long object_type_get_palette_tag_block_offset(e_object_type object_type);
short object_type_get_datum_size(e_object_type object_type);
short object_types_get_maximum_datum_size(void);
e_object_type object_type_from_group_tag(unsigned long group_tag);
e_object_type object_type_from_definition_index(long definition_index);
void object_types_initialize(void);
void object_types_dispose(void);
void object_types_initialize_for_new_map(void);
void object_types_dispose_from_old_map(void);
void object_type_initialize_for_new_structure_bsp(long object_index);
void object_type_dispose_from_old_structure_bsp(long object_index);
void object_type_adjust_placement(object_placement_data *data);
bool object_type_new(long object_index, object_placement_data *data, bool *out_of_memory);
void object_type_place(long object_index, s_scenario_object *scenario_object);
void object_type_unplace(long object_index);
void object_type_create_children(long object_index);
void object_type_delete(long object_index);
bool object_type_update(long object_index);
void object_type_move(long object_index);
bool object_type_compute_activation(long object_index, unsigned long const *cluster_activation, bool *out_active);
bool object_type_compute_function_value(long object_index, string_id function, real *value, bool *active);
void object_type_attach_simulation_entity(long object_index);
void object_type_detach_simulation_entity(long object_index);
void object_type_handle_deleted_object(long object_index, long deleted_object_index);
void object_type_handle_deleted_player(long object_index, long deleted_player_index);
void object_type_handle_region_destroyed(long object_index, short region_index, unsigned long damage_region_flags);
bool object_type_handle_parent_destroyed(long object_index);
void object_type_preprocess_node_orientations(long object_index, c_static_flags<255> const *node_mask, long node_orientation_count, real_orientation *node_orientations);
void object_type_preprocess_root_node_matrix(long object_index, real_matrix4x3 *node_matrix);
void object_type_postprocess_node_matrices(long object_index, long node_matrices_count, real_matrix4x3 *node_matrices);
void object_type_reset(long object_index);
void object_type_render_debug(long object_index, short flags);
void object_type_notify_impulse_sound(long object_index, long sound_definition_index, long impulse_sound_index);
e_object_type object_type_search_from_name(char const *tag_name);
void object_type_fix_transform(long object_index, real_point3d *position, real_vector3d *forward, real_vector3d *up);

/* ---------- inline code */

inline ENUM_POSTFIX_INCREMENT(e_object_type)
inline ENUM_PREFIX_INCREMENT(e_object_type)

#endif // __OBJECT_TYPES_H__
