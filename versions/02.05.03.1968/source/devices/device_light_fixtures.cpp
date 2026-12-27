/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_light_fixtures.h"
#include "devices/devices.h"
#include "objects/objects.h"

/* ---------- public code */

void light_fixtures_initialize(void)
{
}

void light_fixtures_dispose(void)
{
}

void light_fixtures_initialize_for_new_map(void)
{
}

void light_fixtures_dispose_from_old_map(void)
{
}

void light_fixture_place(long light_fixture_index, s_scenario_light_fixture *scenario_light_fixture)
{
	light_fixture_datum *light_fixture = light_fixture_get(light_fixture_index);

	device_add_scenario_information(light_fixture_index, &scenario_light_fixture->device);

	light_fixture->light_fixture.color = scenario_light_fixture->light_fixture.color;
	light_fixture->light_fixture.intensity = scenario_light_fixture->light_fixture.intensity;
	light_fixture->light_fixture.falloff_angle = scenario_light_fixture->light_fixture.falloff_angle;
	light_fixture->light_fixture.cutoff_angle = scenario_light_fixture->light_fixture.cutoff_angle;
}

bool light_fixture_new(long light_fixture_index)
{
	return true;
}

void light_fixture_delete(long light_fixture_index)
{
}

bool light_fixture_update(long light_fixture_index)
{
	return true;
}
