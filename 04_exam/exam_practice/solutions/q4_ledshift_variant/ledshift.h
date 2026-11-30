#ifndef __LEDSHIFT_H__
#define __LEDSHIFT_H__

#define SHIFT_MAGIC 'S'

#define DIR_LEFT	0	/* bit0 -> bit7 방향 (LED1 -> LED8) */
#define DIR_RIGHT	1	/* bit7 -> bit0 방향 */

typedef struct {
	unsigned char led;			/* 현재 LED 값 */
	unsigned char dir;			/* DIR_LEFT / DIR_RIGHT */
	unsigned char paused;		/* 1 이면 일시정지 */
	unsigned long timer_val;	/* 이동 주기 (jiffies) */
	unsigned long count;		/* open 이후 이동한 횟수 */
} __attribute__((packed)) shift_state;

#define SHIFT_RESET		_IO( SHIFT_MAGIC, 0 )
#define SHIFT_GETSTATE	_IOR( SHIFT_MAGIC, 1, shift_state )
#define SHIFT_MAXNR		2

#endif
