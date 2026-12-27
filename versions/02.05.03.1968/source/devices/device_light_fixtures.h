#ifndef __DEVICE_LIGHT_FIXTURES_H__
#define __DEVICE_LIGHT_FIXTURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "math/color_math.h"

/* ---------- types */

struct _light_fixture_definition
{
	unsigned long unused[16];
};

struct light_fixture_definition
{
	_object_definition object;
	_device_definition device;
	_light_fixture_definition light_fixture;
};

struct _light_fixture_datum
{
	real_rgb_color color;
	real intensity;
	real falloff_angle;
	real cutoff_angle;
};

struct light_fixture_datum
{
	long definition_index;
	_object_datum object;
	_device_datum device;
	_light_fixture_datum light_fixture;
};

struct s_scenario_light_fixture_datum
{
	real_rgb_color color;
	real intensity;
	real falloff_angle;
	real cutoff_angle;
};

struct s_scenario_light_fixture
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_device_datum device;
	s_scenario_light_fixture_datum light_fixture;
};

/* ---------- macros */

#define light_fixture_get(index) ((light_fixture_datum *)object_get_and_verify_type(index, _object_mask_light_fixture))

/* ---------- prototypes */

void light_fixtures_initialize(void);
void light_fixtures_dispose(void);
void light_fixtures_initialize_for_new_map(void);
void light_fixtures_dispose_from_old_map(void);
void light_fixture_place(long light_fixture_index, s_scenario_light_fixture *scenario_light_fixture);
bool light_fixture_new(long light_fixture_index);
void light_fixture_delete(long light_fixture_index);
bool light_fixture_update(long light_fixture_index);

#endif // __DEVICE_LIGHT_FIXTURES_H__
