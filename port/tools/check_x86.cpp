/* ---------- headers */

#include <stdio.h>

/* ---------- public code */

int main()
{
	static_assert(sizeof(void *) == 4, "OpenH2 requires 32-bit pointers");
	printf("Pointer size: %zu bytes\n", sizeof(void *));
	return 0;
}
