/* ---------- headers */

#include "cseries/cseries.h"
#include "models/model_definitions.h"

/* ---------- globals */

char const *global_model_state_names[k_number_of_model_states] =
{
	"standard",
	"minor damage",
	"medium damage",
	"major damage",
	"destroyed"
};
