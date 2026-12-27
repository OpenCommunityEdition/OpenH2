/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/cinematics_definitions.h"
#include "scenario/scenario.h"

/* ---------- globals */

GLOBAL_TAG_FLAGS(scenario_cutscene_camera_flags, NUMBER_OF_SCENARIO_CUTSCENE_CAMERA_FLAGS)
{
	"edit as relative"
};

GLOBAL_TAG_ENUM(scenario_cutscene_camera_types, k_number_of_scenario_camera_types)
{
	"normal",
	"ignore target orientation",
	"dolly",
	"ignore target updates"
};
