/* libtiff uses the descriptor operations declared in io.h on Windows. */
#ifndef __OPENH2_LINUX_IO_H__
#define __OPENH2_LINUX_IO_H__

#include <fcntl.h>
#include <unistd.h>

/* Linux file descriptors always transfer bytes without text translation. */
#define O_BINARY 0

#endif // __OPENH2_LINUX_IO_H__
