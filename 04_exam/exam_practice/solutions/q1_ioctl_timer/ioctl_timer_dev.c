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
#include "ioctl_timer.h"

#define   CALL_DEV_NAME            "kerneltimer"
#define   CALL_DEV_MAJOR            230

extern int ledkey_init(void);
extern void ledkey_deinit(void);
extern void led_write_val(unsigned char);
extern unsigned char key_read_val(void);

static int timerVal = 50;
module_param(timerVal, int, 0);
static int ledVal = 0;
static int timerRunning = 0;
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
static  loff_t ledkey_llseek (struct file *filp, loff_t off, int whence )
{
    printk( "call llseek -> off : %08X, whenec : %08X\n", (unsigned int)off, whence );
    return 0x23;
}
static ssize_t ledkey_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
	unsigned char val;
	val = key_read_val();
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
	timer_info ctrl_info;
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
			if(!timerRunning)
			{
				timerRunning = 1;
				mod_timer(&timerLed, jiffies + timerVal);
			}
			break;
		case TIMER_STOP:
			if(timerRunning)
			{
				timerRunning = 0;
				del_timer_sync(&timerLed);
			}
			break;
		case TIMER_VALUE:
			err = copy_from_user((void *)&ctrl_info, (void *)arg, size);
			if(err != 0)
				return -EFAULT;
			if(ctrl_info.timer_val == 0)
				return -EINVAL;
			timerVal = ctrl_info.timer_val;
			break;
		case TIMER_GETSTATE:
			ctrl_info.timer_val = timerVal;
			ctrl_info.led_val = ledVal;
			ctrl_info.running = timerRunning;
			err = copy_to_user((void *)arg, (void *)&ctrl_info, size);
			if(err != 0)
				return -EFAULT;
			break;
		default:
			return -EINVAL;
	}
    return 0;
}
static int ledkey_release (struct inode *inode, struct file *filp)
{
    printk( "call release \n" );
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
    .llseek   = ledkey_llseek,
    .release  = ledkey_release,
};
static int ledkeydev_init(void)
{
    int result;
    printk( "call ledkey_init \n" );
	result = ledkey_init();
	if(result < 0)
		return result;
    led_write_val(0);
	timer_setup(&timerLed, kerneltimer_func, 0);	// open 되기 전에 준비

    result = register_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME, &ledkey_fops);
    if (result < 0)
	{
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
	ledkey_deinit();
    unregister_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME );
}
module_init(ledkeydev_init);
module_exit(ledkeydev_exit);

MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("test moudle");
MODULE_LICENSE("Dual BSD/GPL");
