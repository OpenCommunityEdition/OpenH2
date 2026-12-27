/* rpcrt4.dll for wibo, which runs cl.exe on Linux. With /ZI the compiler front end keeps an .idb file, and the library that writes
   it (mspdbcore.dll) wants an identifier for it. wibo has no UuidCreate. Only the .idb gets the number, and nobody keeps that. */

int __stdcall UuidCreate(unsigned char *uuid)
{
	int index;

	for (index = 0; index < 16; index++)
	{
		uuid[index] = (unsigned char)(index + 1);
	}
	return 0;
}
