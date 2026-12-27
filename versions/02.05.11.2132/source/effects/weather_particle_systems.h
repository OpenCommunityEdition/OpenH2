#ifndef __WEATHER_PARTICLE_SYSTEMS_H__
#define __WEATHER_PARTICLE_SYSTEMS_H__
#pragma once

/* ---------- prototypes/WEATHER_PARTICLE_SYSTEMS.CPP */

void weather_particle_systems_initialize(void);
void weather_particle_systems_initialize_for_new_map(void);
void weather_particle_system_new(short system_index, long definition_index, real scale);
void weather_particle_system_delete(short system_index);
void weather_particle_systems_dispose_from_old_map(void);
void weather_particle_systems_dispose(void);
void weather_particle_systems_render(void);

#endif // __WEATHER_PARTICLE_SYSTEMS_H__
