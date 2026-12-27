/* The object between panorama_user_history and network_event: no assertion or string names the file or its functions, the names are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_achievements.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_user_history.h"
#include "networking/panorama/panorama_user_profile.h"

/* ---------- types */

/* everything that Live stores for the user */
class c_panorama
{
public:
	c_panorama_friends friends;
	c_panorama_favorites favorites;
	c_panorama_user_history user_history;
	c_panorama_achievements achievements;
	c_panorama_user_profile user_profile;
};

/* ---------- private variables */

static c_panorama g_panorama;

/* ---------- public code */

void panorama_initialize(void)
{
	g_panorama.friends.initialize();
	g_panorama.favorites.initialize();
	g_panorama.user_history.initialize();
	g_panorama.achievements.initialize();
	g_panorama.user_profile.initialize();
}

void panorama_dispose(void)
{
	g_panorama.user_profile.dispose();
	g_panorama.achievements.dispose();
	g_panorama.user_history.dispose();
	g_panorama.favorites.dispose();
	g_panorama.friends.dispose();
}

void panorama_update(void)
{
	g_panorama.friends.update();
	g_panorama.favorites.update();
	g_panorama.user_history.update();
	g_panorama.achievements.update();
	g_panorama.user_profile.update();
}

c_panorama_friends *panorama_friends_get(void)
{
	return &g_panorama.friends;
}

c_panorama_favorites *panorama_favorites_get(void)
{
	return &g_panorama.favorites;
}

c_panorama_user_history *panorama_user_history_get(void)
{
	return &g_panorama.user_history;
}

c_panorama_achievements *panorama_achievements_get(void)
{
	return &g_panorama.achievements;
}

c_panorama_user_profile *panorama_user_profile_get(void)
{
	return &g_panorama.user_profile;
}
