/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/contrail_definitions.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	NUMBER_OF_SHADER_EFFECT_FLAGS = 3,
	NUMBER_OF_SHADER_EFFECT_SECONDARY_MAP_ANCHORS = 3,
	NUMBER_OF_SHADER_EFFECT_MAP_USER_FLAGS = 1
};

/* ---------- globals */

static char const *shader_framebuffer_blend_functions_enum_strings[] =
{
	"alpha blend",
	"multiply",
	"double multiply",
	"add",
	"subtract",
	"component min",
	"component max",
	"alpha-multiply add",
	"constant color blend",
	"inverse constant color blend",
	"none"
};

enum_definition shader_framebuffer_blend_functions_enum = { NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS, shader_framebuffer_blend_functions_enum_strings };

static char const *shader_framebuffer_fade_modes_enum_strings[] =
{
	"none",
	"fade when perpendicular",
	"fade when parallel"
};

enum_definition shader_framebuffer_fade_modes_enum = { NUMBER_OF_SHADER_FRAMEBUFFER_FADE_MODES, shader_framebuffer_fade_modes_enum_strings };

/* no field uses these three any more */
TAG_FLAGS(shader_radiosity_flags, 3)
{
	"simple parameterization#lightmap texture parametrization should correspond to diffuse texture parametrization",
	"ignore normals#light independent of normals (trees)",
	"transparent lit"
};

TAG_ENUM(shader_detail_level_enum, 4)
{
	"high",
	"medium",
	"low",
	"turd"
};

TAG_FLAGS(old_shader_flags, 0)
{
	"none"
};

static char const *shader_effect_flags_strings[] =
{
	"sort bias",
	"nonlinear tint",
	"don't overdraw fp weapon"
};

flags_definition shader_effect_flags = { NUMBER_OF_SHADER_EFFECT_FLAGS, shader_effect_flags_strings };

static char const *shader_effect_secondary_map_anchors_enum_strings[] =
{
	"with primary",
	"with screen space",
	"zsprite"
};

enum_definition shader_effect_secondary_map_anchors_enum = { NUMBER_OF_SHADER_EFFECT_SECONDARY_MAP_ANCHORS, shader_effect_secondary_map_anchors_enum_strings };

static char const *shader_effect_map_flags_strings[] =
{
	"unfiltered"
};

flags_definition shader_effect_map_flags = { NUMBER_OF_SHADER_EFFECT_MAP_USER_FLAGS, shader_effect_map_flags_strings };
