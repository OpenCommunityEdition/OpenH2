#ifndef __BUILD_FOG_H__
#define __BUILD_FOG_H__
#pragma once

/* ---------- types */

class connected_geometry;
class error_report_state;
class structure_builder;
struct scenario;
struct structure_bsp;

/* ---------- prototypes */

bool build_fog(structure_bsp *structure, scenario const *scenario, structure_builder const *builder, connected_geometry const *connected, error_report_state *errors);
bool build_fog_for_clusters(structure_bsp *structure, scenario const *scenario, error_report_state *errors);

#endif // __BUILD_FOG_H__
