#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/fcntl.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include "ledkey_mod.h"

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230

extern int keyNum;
extern spinlock_t keyLock;
extern unsigned long flags;
extern struct wait_queue_head WaitQueue_Read;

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
	led_write_val(val);
    return count;
}
static long ledkey_ioctl (struct file *filp, unsigned int cmd, unsigned long arg)
{
    printk( "call ioctl -> cmd : %08X, arg : %08X \n", cmd, (unsigned int)arg );
    return 0x53;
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
