#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/timer.h>
#include <linux/gpio.h>
#include <linux/moduleparam.h>

#define DEBUG 1
static int timerVal = 100;
module_param(timerVal, int, 0);
static int ledVal = 0;
module_param(ledVal, int, 0);
static struct timer_list timerLed;

static void kerneltimer_func(struct timer_list *t)
{
#if DEBUG
	pr_info("ledval : %#04x\n", (unsigned int)ledVal);
#endif

	ledVal = ~ledVal & 0xff;
	mod_timer(t, jiffies + timerVal);
}

static int kerneltimer_registertimer(void)
{
#if DEBUG
	pr_info("timerVal : %d, sec : %d\n", timerVal, timerVal / HZ);
#endif

	timer_setup(&timerLed, kerneltimer_func, 0);
	timerLed.expires = jiffies + timerVal;
	add_timer(&timerLed);
	return 0;
}
static int kerneltimer_init(void)
{
#if DEBUG
	printk("timerVal : %d, sec : %d\n", timerVal, timerVal/HZ);
#endif
	kerneltimer_registertimer();
	return 0;
}

static void kerneltimer_exit(void)
{
	if(timer_pending(&timerLed))
		del_timer_sync(&timerLed);
}

module_init(kerneltimer_init);
module_exit(kerneltimer_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("Kernel Timer Example");

