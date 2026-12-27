#ifndef __SCENARIO_MULTIPLAYER_SETTINGS_H__
#define __SCENARIO_MULTIPLAYER_SETTINGS_H__
#pragma once

/* ---------- prototypes */

/* what a new scenario needs to run as a multiplayer map; the name is a guess */
void scenario_set_default_multiplayer_settings(struct scenario *loaded_scenario);

/* what the import of a structure does with the scenario of a multiplayer map; the name is a guess */
void scenario_set_type_multiplayer(struct scenario *loaded_scenario);

/* reads a picture with GDI+; gives back a text for the user when it fails. The name is a guess */
wchar_t const *bitmap_new_from_image_file(struct s_file_reference const *file, struct bitmap_data **out_bitmap);

#endif // __SCENARIO_MULTIPLAYER_SETTINGS_H__
