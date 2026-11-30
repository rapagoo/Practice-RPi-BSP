#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/fcntl.h>
#include <linux/uaccess.h>
#include <linux/timer.h>
#include <linux/moduleparam.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <linux/poll.h>
#include <linux/jiffies.h>
#include "ledkey_mod.h"
#include "ledshift.h"

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230

extern int keyNum;
extern spinlock_t keyLock;
extern struct wait_queue_head WaitQueue_Read;
/*
 * ledkey_mod.c 의 전역 flags 는 사용하지 않는다.
 * 이 파일은 keyLock, stLock 두 개의 락을 쓰므로 같은 전역 flags 를 공유하면
 * 서로의 저장값을 덮어쓸 수 있다 -> 함수마다 지역변수 flags 사용
 */

static int timerVal = 50;
module_param(timerVal, int, 0);

static shift_state st;					// stLock 으로 보호
static DEFINE_SPINLOCK(stLock);
static struct timer_list timerLed;

#define DEBOUNCE_JIFFIES	20			// (심화) 0.2초
static unsigned long lastKeyJiffies;	// stLock 으로 보호

static void state_reset(void)			// stLock 잡은 상태에서 호출
{
	st.led = 0x01;
	st.dir = DIR_LEFT;
	st.paused = 0;
	st.timer_val = timerVal;
	st.count = 0;
}

static void kerneltimer_func(struct timer_list *t)
{
	unsigned long flags;
	unsigned long next;

	spin_lock_irqsave(&stLock, flags);
	if(!st.paused)
	{
		if(st.dir == DIR_LEFT)
			st.led = (st.led << 1) | (st.led >> 7);
		else
			st.led = (st.led >> 1) | (st.led << 7);
		st.count++;
		led_write_val(st.led);
	}
	next = st.timer_val;
	spin_unlock_irqrestore(&stLock, flags);

	mod_timer(t, jiffies + next);
}

static int ledkey_open (struct inode *inode, struct file *filp)
{
	unsigned long flags;
    int num0 = MAJOR(inode->i_rdev);
    int num1 = MINOR(inode->i_rdev);
    printk( "call open -> major : %d\n", num0 );
    printk( "call open -> minor : %d\n", num1 );
	try_module_get(THIS_MODULE);

	spin_lock_irqsave(&keyLock, flags);
	keyNum = 0;
	spin_unlock_irqrestore(&keyLock, flags);

	spin_lock_irqsave(&stLock, flags);
	state_reset();
	lastKeyJiffies = jiffies - DEBOUNCE_JIFFIES;	// 0으로 두면 부팅 후 5분간 키가 무시됨(jiffies 초기값이 음수)
	led_write_val(st.led);
	spin_unlock_irqrestore(&stLock, flags);

	mod_timer(&timerLed, jiffies + timerVal);
    return 0;
}

static ssize_t ledkey_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
	unsigned long flags;
	unsigned char val;

    if(!(filp->f_flags & O_NONBLOCK))
    {
        if(wait_event_interruptible(WaitQueue_Read, keyNum != 0))
            return -ERESTARTSYS;    //시그널에 깨어날때
    }

	spin_lock_irqsave(&keyLock, flags);
	val = keyNum;
	if(val != 0)
		keyNum = 0;
	spin_unlock_irqrestore(&keyLock, flags);

	if(val != 0)
	{
		spin_lock_irqsave(&stLock, flags);
#if 1	/* (심화) 디바운스 : 직전 키 후 0.2초 안에 들어온 키는 무시 */
		if(time_before(jiffies, lastKeyJiffies + DEBOUNCE_JIFFIES))
			val = 0;
		else
			lastKeyJiffies = jiffies;
#endif
		switch(val)
		{
			case 1: st.dir = DIR_LEFT; break;
			case 2: st.dir = DIR_RIGHT; break;
			case 3: st.timer_val = max(st.timer_val / 2, 5UL); break;
			case 4: st.timer_val = min(st.timer_val * 2, 200UL); break;
			case 5: st.paused = 1; break;
			case 6: st.paused = 0; break;
		}
		spin_unlock_irqrestore(&stLock, flags);
	}

	put_user(val,buf);
    return count;
}

static ssize_t ledkey_write (struct file *filp, const char *buf, size_t count, loff_t *f_pos)
{
	unsigned long flags;
	unsigned char val=0;
    printk( "call write -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
	get_user(val, buf);
	if(val != 0)
	{
		spin_lock_irqsave(&stLock, flags);
		st.led = val;
		led_write_val(st.led);
		spin_unlock_irqrestore(&stLock, flags);
	}
    return count;
}

static long ledkey_ioctl (struct file *filp, unsigned int cmd, unsigned long arg)
{
	unsigned long flags;
    int err=0, size;
	shift_state ctrl_info;
    printk( "call ioctl -> cmd : %08X, arg : %08X \n", cmd, (unsigned int)arg );

    if(_IOC_TYPE(cmd) != SHIFT_MAGIC) return -EINVAL;
    if(_IOC_NR(cmd) >= SHIFT_MAXNR) return -EINVAL;
    size = _IOC_SIZE(cmd);
    if(size)
    {
        if(_IOC_DIR(cmd) & _IOC_READ)
            err = access_ok((void*)arg,size);
        if(_IOC_DIR(cmd) & _IOC_WRITE)
            err = access_ok((void*)arg,size);
        if(!err) return -EFAULT;
    }
	switch(cmd)
	{
		case SHIFT_RESET:
			spin_lock_irqsave(&stLock, flags);
			state_reset();
			led_write_val(st.led);
			spin_unlock_irqrestore(&stLock, flags);
			break;
		case SHIFT_GETSTATE:
			spin_lock_irqsave(&stLock, flags);
			ctrl_info = st;		// 락 안에서는 복사만, copy_to_user 는 락 밖에서 (sleep 가능)
			spin_unlock_irqrestore(&stLock, flags);
			err = copy_to_user((void *)arg, (void *)&ctrl_info, size);
			if(err != 0)
				return -EFAULT;
			break;
		default:
			return -EINVAL;
	}
    return 0;
}

static __poll_t ledkey_poll(struct file *filp, struct poll_table_struct *wait)
{
	unsigned long flags;
    unsigned int mask = 0;
    if(wait->_key & POLLIN)
        poll_wait(filp, &WaitQueue_Read, wait);

    spin_lock_irqsave(&keyLock, flags);
    if(keyNum != 0)
        mask |= POLLIN | POLLRDNORM;
    spin_unlock_irqrestore(&keyLock, flags);

    return mask;
}

static int ledkey_release (struct inode *inode, struct file *filp)
{
    printk( "call release \n" );
	del_timer_sync(&timerLed);
	led_write_val(0);
	module_put(THIS_MODULE);
    return 0;
}

struct file_operations ledkey_fops =
{
//    .owner    = THIS_MODULE,
    .open     = ledkey_open,
    .read     = ledkey_read,
    .write    = ledkey_write,
	.unlocked_ioctl = ledkey_ioctl,
	.poll	  = ledkey_poll,
    .release  = ledkey_release,
};
static int ledkeydev_init(void)
{
    int result;
    printk( "call ledkey_init \n" );
	result = ledkey_init();
	if(result < 0)
		return result;
	result = key_irq_init();
	if(result < 0)
	{
		ledkey_deinit();
		return result;
	}
    led_write_val(0);
	timer_setup(&timerLed, kerneltimer_func, 0);	// open 되기 전에 준비

    result = register_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME, &ledkey_fops);
    if (result < 0)
	{
		key_irq_deinit();
		ledkey_deinit();
		return result;
	}
    return 0;
}
static void ledkeydev_exit(void)
{
    printk( "call ledkey_exit \n" );
	del_timer_sync(&timerLed);
	led_write_val(0);
	key_irq_deinit();
	ledkey_deinit();
    unregister_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME );
}
module_init(ledkeydev_init);
module_exit(ledkeydev_exit);

MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("test moudle");
MODULE_LICENSE("Dual BSD/GPL");
