#ifndef __VISIBILITY_PORTAL_ACTIVATION_H__
#define __VISIBILITY_PORTAL_ACTIVATION_H__
#pragma once

/* ---------- prototypes */

void portal_activation_initialize(void);
void portal_activation_dispose(void);
void portal_activation_initialize_for_new_map(void);
void portal_activation_dispose_from_old_map(void);
void portal_activation_initialize_for_new_structure_bsp(void);
void portal_activation_dispose_from_old_structure_bsp(void);
#ifdef TAG_BUILD
void portal_activation_build_door_portals(void);
#endif
void portal_activation_set_portal_active(long structure_portal_index, bool active);
bool portal_activation_portal_is_active(long structure_portal_index);

#endif // __VISIBILITY_PORTAL_ACTIVATION_H__
