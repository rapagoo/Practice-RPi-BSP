#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/timer.h>
#include <linux/gpio.h>
#include <linux/moduleparam.h>

#define DEBUG 1
static int timerVal = 100;  // f=100Hz, T=1/100=10ms, 100*10ms=1Sec 
module_param(timerVal, int, 0);
static int ledVal = 0;
module_param(ledVal, int, 0);
static struct timer_list timerLed;

extern int ledkey_init(void);
extern void ledkey_deinit(void);
extern void led_write_val(unsigned char);
extern unsigned char key_read_val(void);

// 타이머 콜백 함수
static void kerneltimer_func(struct timer_list *t)
{
#if DEBUG
    pr_info("ledval : %#04x\n", (unsigned int)ledVal);
#endif
	led_write_val((unsigned char)ledVal);
    ledVal = ~ledVal & 0xff;
    
    // 다음 타이머 주기를 위해 mod_timer 재설정
    mod_timer(t, jiffies + timerVal);
}

static int kerneltimer_registertimer(void)
{
#if DEBUG
    pr_info("timerVal : %d , sec : %d \n", timerVal, timerVal / HZ);
#endif

    // 1. 타이머 정적/동적 초기화 및 콜백 연결 (모듈 로드 시 1회 수행)
    timer_setup(&timerLed, kerneltimer_func, 0);

    // 2. 최초 만료 시간 설정 및 타이머 등록
    timerLed.expires = jiffies + timerVal;
    add_timer(&timerLed);
    return 0;
}
static int kerneltimer_init(void)
{

	// 커널 타이머 등록 
	ledkey_init();
	led_write_val(0xff);
    kerneltimer_registertimer();
	pr_info("call kerneltimer_init()\n");
    return 0;
}

static void kerneltimer_exit(void)
{
    // 타이머가 동작 중이면 안전하게 제거
	if (timer_pending(&timerLed)) 
		del_timer_sync(&timerLed);
	led_write_val(0);
	ledkey_deinit();
	pr_info("call kerneltimer_exit()\n");
}

module_init(kerneltimer_init);
module_exit(kerneltimer_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("Kernel Timer Example");
