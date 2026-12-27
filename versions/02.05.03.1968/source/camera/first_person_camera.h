#ifndef __FIRST_PERSON_CAMERA_H__
#define __FIRST_PERSON_CAMERA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct first_person_camera
{
	real last_field_of_view;
	real unknown4; /* set to 0, never read */
};

/* ---------- prototypes */

void first_person_camera_new(first_person_camera *camera);
void first_person_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
void first_person_camera_fake(long unit_index, observer_command *result);
void first_person_camera_update(void *camera_data, camera_control const *controls, observer_command *result);

#endif // __FIRST_PERSON_CAMERA_H__
