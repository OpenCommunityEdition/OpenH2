#ifndef __ASYNC_IO_H__
#define __ASYNC_IO_H__
#pragma once

/* One producer owns initialisation, submission and shutdown. */
bool async_io_start(void);
void async_io_wait(bool volatile const *done);
void async_io_stop(void);

#endif
