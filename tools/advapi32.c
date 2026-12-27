/* advapi32.dll for wibo, which runs cl.exe on Linux. Visual C++ 7.0 loads three functions from it when it writes a precompiled
   header (/Yc), and wibo's own advapi32 has none of them. The random bytes only mark the header and the objects made with it as
   belonging together, so fixed ones do. bootstrap.py compiles this file with the compiler itself and puts the DLL beside cl.exe.
   Windows has the real one. */

typedef unsigned char byte;

int __stdcall CryptAcquireContextA(unsigned long *provider, char const *container, char const *name, unsigned long type, unsigned long flags)
{
	*provider = 1;
	return 1;
}

int __stdcall CryptGenRandom(unsigned long provider, unsigned long size, byte *buffer)
{
	unsigned long index;

	for (index = 0; index < size; index++)
	{
		buffer[index] = (byte)(index + 1);
	}
	return 1;
}

int __stdcall CryptReleaseContext(unsigned long provider, unsigned long flags)
{
	return 1;
}
