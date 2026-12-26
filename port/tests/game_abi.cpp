/* ---------- headers */

#include "xbox/shell.h"

/* ---------- types */

/* Compile the two sides independently with the game and host flags. */
struct s_callback_data
{
	unsigned long slot : 5;
	unsigned long flags : 27;
	unsigned short text[2];
};

class c_receiver
{
public:
	virtual long receive(s_callback_data const *data) = 0;
};

static_assert(sizeof(s_callback_data) == 8);
static_assert(__builtin_offsetof(s_callback_data, text) == 4);

/* ---------- prototypes */

void run(void);
void halt(void);
long __stdcall dispatch(c_receiver *receiver, s_callback_data const *data, decltype(shell_platform_run) *invoke);

#ifdef GAME_CALLER
/* ---------- classes */

class c_test_receiver : public c_receiver
{
public:
	long receive(s_callback_data const *data) override
	{
		return data->text[0] == L'\u03a9' && data->slot == 17 && data->flags == 0x456789 ? 31 : -1;
	}
};

/* ---------- globals */

static int run_count;
static int halt_count;

/* ---------- public code */

void run(void)
{
	++run_count;
	throw 17;
}

void halt(void)
{
	++halt_count;
}

static unsigned long control(void)
{
	unsigned short x87;
	__asm__ volatile("fnstcw %0" : "=m"(x87));
	return (unsigned long)x87 << 16 | (__builtin_ia32_stmxcsr() & 0xffc0);
}

int main(void)
{
	c_test_receiver receiver;
	s_callback_data data = { 17, 0x456789, { 0x03a9, 0 } };
	unsigned long initial = control();

	for (int i = 0; i < 64; ++i)
	{
		long result = dispatch(&receiver, &data, [](void (*start)(), void (*stop)())
		{
			try
			{
				start();
			}
			catch (int value)
			{
				if (value == 17)
					stop();
			}
		});
		if (run_count != i + 1 || halt_count != i + 1 || result != 31 || control() != initial)
			return 1;
	}
	return 0;
}
#else
/* ---------- public code */

long __stdcall dispatch(c_receiver *receiver, s_callback_data const *data, decltype(shell_platform_run) *invoke)
{
	static unsigned long frame;
	unsigned long current = (unsigned long)__builtin_frame_address(0);
	if (frame && frame != current)
		return -1;
	frame = current;
	if (data->slot != 17 || data->flags != 0x456789 || data->text[0] != 0x03a9)
		return -1;
	/* The game owns both callbacks. */
	invoke(run, halt);
	return receiver->receive(data);
}
#endif
