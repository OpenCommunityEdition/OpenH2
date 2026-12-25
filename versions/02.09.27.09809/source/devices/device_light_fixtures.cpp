/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_light_fixtures.h"
#include "objects/objects.h"

/* ---------- public code */

void light_fixture_place(long light_fixture_index, s_scenario_light_fixture *scenario_light_fixture)
{
	light_fixture_datum *light_fixture = light_fixture_get(light_fixture_index);

	light_fixture->light_fixture.color = scenario_light_fixture->light_fixture.color;
	light_fixture->light_fixture.intensity = scenario_light_fixture->light_fixture.intensity;
	light_fixture->light_fixture.falloff_angle = scenario_light_fixture->light_fixture.falloff_angle;
	light_fixture->light_fixture.cutoff_angle = scenario_light_fixture->light_fixture.cutoff_angle;
}
