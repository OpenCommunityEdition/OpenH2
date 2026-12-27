/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/widgets/glow_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static bool glow_postprocess(long tag_index, glow_definition *definition, bool for_runtime);

/* ---------- globals */

TAG_ENUM(glow_boundary_effect_enum, NUMBER_OF_GLOW_EFFECT_BOUNDARY_TYPES)
{
	"bounce",
	"wrap"
};

TAG_ENUM(glow_normal_particle_distribution_enum, NUMBER_OF_NORMAL_PARTICLE_DISTRIBUTION_TYPES)
{
	"distributed randomly",
	"distributed uniformly"
};

TAG_ENUM(glow_trailing_particle_distribution_enum, NUMBER_OF_TRAILING_PARTICLE_EMISSION_PATTERNS)
{
	"emit vertically",
	"emit normal (up)",
	"emit randomly"
};

TAG_ENUM(glow_attachment_enum, NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS + 1)
{
	"NONE",
	"A out",
	"B out",
	"C out",
	"D out"
};

TAG_FLAGS(glow_flags, NUMBER_OF_GLOW_FLAGS)
{
	"modify particle color in range",
	"particles move backwards",
	"partices move in both directions",
	"trailing particles fade over time",
	"trailing particles shrink over time",
	"trailing particles slow over time"
};

TAG_GROUP_FULL(glow, GLOW_DEFINITION_TAG, 1, sizeof(glow_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, glow_postprocess, NULL, NULL, NULL)
{
	{ _field_string, "attachment marker#the marker name that the glow should be attached to" },
	{ _field_short_integer, "number of particles#the number of particles that comprise the glow system" },
	{ _field_enum, "boundary effect#particles behavior on reaching the end of an object", &glow_boundary_effect_enum },
	{ _field_enum, "normal particle distribution#distribution of the normal particles about the object", &glow_normal_particle_distribution_enum },
	{ _field_enum, "trailing particle distribution#distribution of the trailing particles about the object", &glow_trailing_particle_distribution_enum },
	{ _field_long_flags, "glow flags", &glow_flags },
	FIELD_PAD(28),
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real, "particle rotational velocity#radians per second" },
	{ _field_real, "particle rot vel mul low#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_real, "particle rot vel mul high#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real, "effect rotational velocity#in radians per second" },
	{ _field_real, "effect rot vel mul low#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_real, "effect rot vel mul high#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real, "effect translational velocity#in world units per second" },
	{ _field_real, "effect trans vel mul low#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_real, "effect trans vel mul high#multiplied by overall velocity; only used if controlled by attachment" },
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real, "min distance particle to object#in world units" },
	{ _field_real, "max distance particle to object#in world units" },
	{ _field_real, "distance to object mul low#multiplied by particle distance; only used if controlled by attachment" },
	{ _field_real, "distance to object mul high#multiplied by particle distance; only used if controlled by attachment" },
	FIELD_PAD(8),
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real_bounds, "particle size bounds:world units#size of particles" },
	{ _field_real_bounds, "size attachment multiplier#multiplied by particle size; only used if controlled by attachment" },
	{ _field_enum, "attachment", &glow_attachment_enum },
	FIELD_PAD(2),
	{ _field_real_argb_color, "color_bound_0#the color of all particles will vary between color bound 0 and color bound 1" },
	{ _field_real_argb_color, "color_bound_1#the color of all particles will vary between color bound 0 and color bound 1" },
	{ _field_real_argb_color, "scale color 0#used to scale the particle color; only used if controlled by attachment" },
	{ _field_real_argb_color, "scale color 1#used to scale the particle color; only used if controlled by attachment" },
	{ _field_real, "color rate of change#for glow effects that dynamically control particle color; sets rate of change" },
	{ _field_real, "fading percentage of glow#percentage of the glow that is fading at any given time" },
	{ _field_real, "particle generation freq#frequency in Hz that trailing particles are generated:Hz" },
	{ _field_real, "lifetime of trailing particles#seconds that a trailing particle remains in existence:s" },
	{ _field_real, "velocity of trailing particles:wu/s" },
	{ _field_real, "trailing particle minimum t" },
	{ _field_real, "trailing particle maximum t" },
	FIELD_PAD(52),
	{ _field_tag_reference, "texture", &global_bitmap_reference },
	FIELD_TERMINATOR
};

/* ---------- code */

/* The attachments of the tag begin with none, the ones of the game with the first function. */
static bool glow_postprocess(long tag_index, glow_definition *definition, bool for_runtime)
{
	if (!for_runtime)
	{
		definition->particle_rotational_velocity_attachment_index--;
		definition->effect_rotational_velocity_attachment_index--;
		definition->effect_translational_velocity_attachment_index--;
		definition->distance_to_object_attachment_index--;
		definition->particle_size_attachment_index--;
		definition->color_attachment_index--;
	}

	return true;
}
