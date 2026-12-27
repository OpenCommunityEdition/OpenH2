#ifndef __RASTERIZER_DX9_MOTION_SENSOR_H__
#define __RASTERIZER_DX9_MOTION_SENSOR_H__
#pragma once

/* ---------- constants */

/* The pixel shaders of rasterizer_dx9_motion_sensor.cpp. */
enum
{
	_shader_motion_sensor_blip = 0,
	_shader_motion_sensor_sweep,
	_shader_motion_sensor_mask,
	_shader_motion_sensor_hud,

	_NUM_rasterizer_dx9_motion_sensor
};

#endif // __RASTERIZER_DX9_MOTION_SENSOR_H__
