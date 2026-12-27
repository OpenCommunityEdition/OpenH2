#ifndef __BUILD_PVS_H__
#define __BUILD_PVS_H__
#pragma once

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- prototypes */

bool build_pvs(structure_bsp *structure);
bool build_sky_visibility(structure_bsp *structure);

#endif // __BUILD_PVS_H__
