#ifndef __IOCTL_TIMER_H__
#define __IOCTL_TIMER_H__

#define TIMER_MAGIC 'T'
typedef struct {
	unsigned long timer_val;	// 타이머 주기 (jiffies, HZ=100 -> 100 = 1초)
	unsigned char led_val;		// 현재 LED 출력값
	unsigned char running;		// 타이머 동작중이면 1
} __attribute__((packed)) timer_info;

#define TIMER_START		_IO( TIMER_MAGIC, 0 )
#define TIMER_STOP		_IO( TIMER_MAGIC, 1 )
#define TIMER_VALUE		_IOW( TIMER_MAGIC, 2, timer_info )
#define TIMER_GETSTATE	_IOR( TIMER_MAGIC, 3, timer_info )
#define TIMER_MAXNR		4

#endif
