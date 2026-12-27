/* ole32.dll for wibo, which runs cl.exe on Linux. Visual C++ 7.0 loads two functions from it when it compiles `__interface` or
   `__declspec(uuid(...))`, as in the headers of MFC and ATL, and wibo's own ole32 has only the first. bootstrap.py compiles this file with the
   compiler itself and puts the DLL beside cl.exe. Windows has the real one. */

typedef struct
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	unsigned char data4[8];
} GUID;

/* Where the digits of the text belong, two at a time: bytes of the GUID, or -1 for a '-'. */
static const signed char order[] = {3, 2, 1, 0, -1, 5, 4, -1, 7, 6, -1, 8, 9, -1, 10, 11, 12, 13, 14, 15};

static int digit(unsigned short character)
{
	if (character >= '0' && character <= '9')
		return character - '0';
	if (character >= 'a' && character <= 'f')
		return character - 'a' + 10;
	if (character >= 'A' && character <= 'F')
		return character - 'A' + 10;
	return -1;
}

long __stdcall CLSIDFromString(const unsigned short *text, GUID *guid)
{
	int i;

	if (*text++ != '{')
		return 0x800401F3; /* CO_E_CLASSSTRING */
	for (i = 0; i < sizeof(order); i++)
	{
		if (order[i] < 0)
		{
			if (*text++ != '-')
				return 0x800401F3;
		}
		else
		{
			int high = digit(text[0]);
			int low = high < 0 ? -1 : digit(text[1]);

			if (low < 0)
				return 0x800401F3;
			((unsigned char *)guid)[order[i]] = (unsigned char)(high * 16 + low);
			text += 2;
		}
	}
	return text[0] == '}' && text[1] == 0 ? 0 : 0x800401F3;
}

int __stdcall StringFromGUID2(const GUID *guid, unsigned short *text, int size)
{
	int i;

	if (size < 39)
		return 0;
	*text++ = '{';
	for (i = 0; i < sizeof(order); i++)
	{
		if (order[i] < 0)
		{
			*text++ = '-';
		}
		else
		{
			unsigned char byte = ((const unsigned char *)guid)[order[i]];

			*text++ = "0123456789ABCDEF"[byte >> 4];
			*text++ = "0123456789ABCDEF"[byte & 15];
		}
	}
	*text++ = '}';
	*text = 0;
	return 39;
}
