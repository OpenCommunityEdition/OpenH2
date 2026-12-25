/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_definition_interface.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"

/* ---------- globals */

static c_particle_sprite_definition_interface g_particle_sprite_definition_interface;
static c_particle_model_definition_interface g_particle_model_definition_interface;

/* ---------- public code */

c_particle_definition_interface const *c_particle_definition_interface::get(long tag_index)
{
	c_particle_definition_interface *definition_interface = NULL;

	switch (tag_get_group_tag(tag_index))
	{
	case PARTICLE_DEFINITION_TAG:
		definition_interface = &g_particle_sprite_definition_interface;
		break;
	case PARTICLE_MODEL_DEFINITION_TAG:
		definition_interface = &g_particle_model_definition_interface;
		break;
	}

	if (definition_interface)
	{
		definition_interface->set_tag_index(tag_index);
	}

	return definition_interface;
}

void c_particle_definition_interface::set_tag_index(long tag_index)
{
	m_tag_index = tag_index;
}
