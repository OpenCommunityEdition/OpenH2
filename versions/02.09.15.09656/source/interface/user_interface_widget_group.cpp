/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_group.h"
#include "tag_files/tag_group_tags.h"

/* ---------- public code */

long user_interface_widget_definition_load(char const *name)
{
	return NONE;
}

long user_interface_widget_definition_loaded(char const *name)
{
	return tag_loaded(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, name);
}

s_user_interface_screen_widget_definition const *user_interface_widget_definition_get(long index)
{
	return (s_user_interface_screen_widget_definition const *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, index);
}

s_list_item_skin_definition const *user_interface_list_skin_definition_get(long index)
{
	return (s_list_item_skin_definition const *)tag_get(USER_INTERFACE_LIST_SKIN_DEFINITION_TAG, index);
}

s_user_interface_tag_globals const *user_interface_globals_definition_get(long index)
{
	return (s_user_interface_tag_globals const *)tag_get(USER_INTERFACE_GLOBALS_DEFINITION_TAG, index);
}

s_user_interface_shared_globals const *user_interface_shared_globals_definition_get(long index)
{
	return (s_user_interface_shared_globals const *)tag_get(USER_INTERFACE_SHARED_GLOBALS_DEFINITION_TAG, index);
}

void user_interface_screen_tag_missing(e_screen_id screen_id)
{
	error(_error_silent, "screen tag for screen id #%d is missing", screen_id);
}
