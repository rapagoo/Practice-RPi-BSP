#ifndef __IOCTLTEST_H__
#define __IOCTLTEST_H__

#define IOCTLTEST_MAGIC 'A'
typedef struct {
	unsigned long timer_val;
} __attribute__((packed)) ledkey_data;

#define TIMER_START		_IO( IOCTLTEST_MAGIC, 0 )
#define TIMER_STOP		_IO( IOCTLTEST_MAGIC, 1 )
#define TIMER_VALUE				_IOW( IOCTLTEST_MAGIC, 2, ledkey_data )
#define IOCTLTEST_MAXNR				3

#endif
