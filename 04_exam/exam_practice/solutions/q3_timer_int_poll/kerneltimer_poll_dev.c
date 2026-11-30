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
#include "ledkey_mod.h"
#include "kerneltimer_ioctl.h"

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230

extern int keyNum;
extern spinlock_t keyLock;
extern unsigned long flags;
extern struct wait_queue_head WaitQueue_Read;

static int timerVal = 100;
module_param(timerVal, int, 0);
static int ledVal = 0;
static struct timer_list timerLed;

static void kerneltimer_func(struct timer_list *t)
{
	ledVal = ~ledVal & 0xff;
	led_write_val((unsigned char)ledVal);
	mod_timer(t, jiffies + timerVal);
}

static int ledkey_open (struct inode *inode, struct file *filp)
{
    int num0 = MAJOR(inode->i_rdev);
    int num1 = MINOR(inode->i_rdev);
    printk( "call open -> major : %d\n", num0 );
    printk( "call open -> minor : %d\n", num1 );
	try_module_get(THIS_MODULE);
    return 0;
}

static ssize_t ledkey_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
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

	put_user(val,buf);
    return count;
}

static ssize_t ledkey_write (struct file *filp, const char *buf, size_t count, loff_t *f_pos)
{
	unsigned char val=0;
    printk( "call write -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
	get_user(val, buf);
	ledVal = val;
	led_write_val(val);
    return count;
}

static long ledkey_ioctl (struct file *filp, unsigned int cmd, unsigned long arg)
{
    int err=0, size;
	keyled_data ctrl_info;
    printk( "call ioctl -> cmd : %08X, arg : %08X \n", cmd, (unsigned int)arg );

    if(_IOC_TYPE(cmd) != TIMER_MAGIC) return -EINVAL;
    if(_IOC_NR(cmd) >= TIMER_MAXNR) return -EINVAL;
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
		case TIMER_START:
			if(!timer_pending(&timerLed))
				mod_timer(&timerLed, jiffies + timerVal);
			break;
		case TIMER_STOP:
			del_timer_sync(&timerLed);
			break;
		case TIMER_VALUE:
			err = copy_from_user((void *)&ctrl_info, (void *)arg, size);
			if(err != 0)
				return -EFAULT;
			if(ctrl_info.timer_val == 0)
				return -EINVAL;
			timerVal = ctrl_info.timer_val;
			break;
		default:
			return -EINVAL;
	}
    return 0;
}

static __poll_t ledkey_poll(struct file *filp, struct poll_table_struct *wait)
{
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
	ledVal = 0;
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
