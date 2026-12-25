/* ---------- headers */

#include "cseries/cseries.h"
#include "main/level_definitions.h"

/* ---------- globals */

char const *k_scenario_built_in_patch_file_path = "data\\scenarios\\patch_files\\";

/* ---------- public code */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *definition)
{
	return definition->name[get_current_language()];
}

wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *definition)
{
	return definition->description[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *definition)
{
	return definition->name[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *definition)
{
	return definition->description[get_current_language()];
}
