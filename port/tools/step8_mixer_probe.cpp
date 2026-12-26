/* ---------- headers */

#include "mixer.h"
#include "test_port.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

enum
{
	k_input_frames = 4096,
	k_impulse_frame = 2048
};

/* ---------- globals */

static long checks;
static long failures;

/* ---------- public code */

void TEST_CALL test_result(bool passed, char const *file, int line, char const *condition)
{
	checks++;
	if (!passed)
	{
		fprintf(stderr, "%s(%d) %s\n", file, line, condition);
		failures++;
	}
}

/* Use a fresh mixer for each direction. Let the output gains settle before the impulse. */
int main(int argc, char **argv)
{
	static_assert(sizeof(void *) == 4);
	if (argc == 1)
	{
		test_mixer();
		printf("%ld mixer checks, %ld failures\n", checks, failures);
		return failures || !checks;
	}

	struct s_direction
	{
		char const *name;
		float x, y, z;
	};
	static s_direction const directions[] =
	{
		{ "front", 0, 0, 1 },
		{ "back", 0, 0, -1 },
		{ "above", 0, 1, 0 },
		{ "right", 1, 0, 0 }
	};
	s_direction const *direction = NULL;
	for (s_direction const &candidate : directions)
	{
		if (strcmp(candidate.name, argv[1]) == 0)
			direction = &candidate;
	}
	if (!direction || argc != 2)
		return 2;

	s_mixer_voice_definition const stream = { _mixer_voice_stream, _mixer_format_pcm16, 1, k_mixer_rate, 0, false };
	s_mixer_voice_definition const submix = { _mixer_voice_submix, _mixer_format_pcm16, 1, k_mixer_rate, 0, true };
	s_mixer_output const send = { _mixer_bin_submix, 0 };
	s_mixer_output const outputs[] =
	{
		{ _mixer_bin_3d_front_left, 0 },
		{ _mixer_bin_3d_front_right, 0 },
		{ _mixer_bin_3d_back_left, 0 },
		{ _mixer_bin_3d_back_right, 0 }
	};
	short input[k_input_frames] = {};
	float output[k_input_frames * 2];
	input[k_impulse_frame] = 8192;

	s_mixer_voice *source = mixer_voice_new(&stream);
	s_mixer_voice *voice = mixer_voice_new(&submix);
	mixer_voice_outputs(source, &send, 1);
	mixer_voice_submix(source, voice);
	mixer_voice_outputs(voice, outputs, sizeof(outputs) / sizeof(*outputs));
	mixer_voice_position(voice, direction->x, direction->y, direction->z);
	bool queued = mixer_voice_packet(source, input, sizeof(input), NULL, NULL);
	if (queued)
		mixer_play(output, k_input_frames);
	mixer_voice_delete(source);
	mixer_voice_delete(voice);
	if (!queued)
		return 1;

	for (long frame = 0; frame < k_input_frames; frame++)
		printf("%.9g %.9g\n", output[frame * 2], output[frame * 2 + 1]);
	return 0;
}
