/* ---------- headers */

#include "cseries/cseries.h"

#include <SDL3/SDL.h>

/* ---------- public code */

/* Map the primary desktop locale to sep27's console language choices.
   The game resolves suffixes and falls back to its English table. */
e_language get_current_language(void)
{
	static e_language language = _language_invalid;
	if (language == _language_invalid)
	{
		static char const *const codes[] = { "en", "ja", "de", "fr", "es", "it", "ko", "zh" };
		static_assert(SDL_arraysize(codes) == _language_traditional_chinese + 1);
		SDL_Locale **locales = SDL_GetPreferredLocales(NULL);
		language = _language_english;
		if (locales && locales[0])
		{
			for (unsigned long i = 0; i < SDL_arraysize(codes); i++)
				if (!SDL_strcasecmp(codes[i], locales[0]->language))
					language = (e_language)i;
		}
		SDL_free(locales);
	}
	return language;
}
