#ifndef __PANORAMA_H__
#define __PANORAMA_H__
#pragma once

/* ---------- forward declarations */

class c_panorama_achievements;
class c_panorama_favorites;
class c_panorama_friends;
class c_panorama_user_history;
class c_panorama_user_profile;

/* ---------- prototypes */

void panorama_initialize(void);
void panorama_dispose(void);
void panorama_update(void);
c_panorama_friends *panorama_friends_get(void);
c_panorama_favorites *panorama_favorites_get(void);
c_panorama_user_history *panorama_user_history_get(void);
c_panorama_achievements *panorama_achievements_get(void);
c_panorama_user_profile *panorama_user_profile_get(void);

#endif // __PANORAMA_H__
