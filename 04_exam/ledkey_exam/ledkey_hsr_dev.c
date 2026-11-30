#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>          
#include <linux/errno.h>       
#include <linux/types.h>       
#include <linux/fcntl.h>       
#include <linux/poll.h>
#include <linux/atomic.h>
#include "ledkey_mod.h"
#include <linux/uaccess.h>
#include <linux/timer.h>
#include <linux/moduleparam.h>
#include "ioctl_test.h"

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230      
#define DEBUG 0
extern spinlock_t keyLock;
extern struct wait_queue_head WaitQueue_Read;
// 드라이버가 열려있는지 상태를 나타내는 동기화  변수 (초기값: 0)
static atomic_t ledkey_open_count = ATOMIC_INIT(0);
static int timerVal = 100;
module_param(timerVal, int, 0);
static int ledVal = 0;
module_param(ledVal, int, 0);
static struct timer_list timerLed;
static bool timer_running = false;
static void kerneltimer_func(struct timer_list *t)
{
	led_write_val((unsigned char)ledVal);
	ledVal = ~ledVal & 0xff;
	mod_timer(t, jiffies + timerVal);
}
static int kerneltimer_registertimer(void)
{
#if DEBUG
	pr_info("timerVal : %d, sec : %d\n", timerVal, timerVal / HZ);
#endif
	if (timer_running)
		return 0;
	mod_timer(&timerLed, jiffies + timerVal);
	timer_running = true;
	return 0;
}
static void kerneltimer_stoptimer(void)
{
	del_timer_sync(&timerLed);
	timer_running = false;
}

static int ledkey_open (struct inode *inode, struct file *filp)
{
    int num0 = MAJOR(inode->i_rdev); 
    int num1 = MINOR(inode->i_rdev); 

// 이미 다른 프로세스에 의해 열려있다면 (count가 0이 아니라면)
// atomic_inc_not_zero는 값이 0이 아닐 때만 1을 증가시키고 성공 여부를 반환합니>다.
    if (atomic_read(&ledkey_open_count) > 0)
        return -EBUSY; // 이미 사용 중이라는 에러 코드 반환 (Device or resource busy)
// 처음 접근인 경우 카운트 증가
    atomic_inc(&ledkey_open_count);

    printk( "call open -> major : %d\n", num0 );
    printk( "call open -> minor : %d\n", num1 );
	try_module_get(THIS_MODULE);

	keyDataStruct * pKeyData = (keyDataStruct *)kmalloc(sizeof(keyDataStruct),GFP_KERNEL);
	if(pKeyData==NULL)
		return -ENOMEM;

	memset(pKeyData,0,sizeof(keyDataStruct));

	int ret = key_irq_init(pKeyData);
	if(ret < 0)
	{
		kfree(pKeyData);
		return ret;
	}

	filp->private_data = pKeyData;
    return 0;
}
static ssize_t ledkey_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
	unsigned long val;
	unsigned long flags;
	keyDataStruct *pKeyData = (keyDataStruct *)filp->private_data;
    printk( "call read -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
//	val = key_read_val();

	if(!(filp->f_flags & O_NONBLOCK))
	{
		if(wait_event_interruptible(WaitQueue_Read, pKeyData->keyNum != 0))
			return -ERESTARTSYS;	//시그널에 깨얼날때	
//  		wait_event_interruptible_timeout(WaitQueue_Read, pKeyData->keyNum != 0, 200); //200 * 1/HZ(100) = 2초뒤에 깨어남(key 인터럽트가 발생 되지 않아도)
	}
	spin_lock_irqsave(&keyLock, flags);
	val = pKeyData->keyNum;
	if(val != 0)
		pKeyData->keyNum = 0;
	spin_unlock_irqrestore(&keyLock, flags);

#if 1
//	printk("read() val : %d\n",val);
	put_user(val,buf);
#else
	int ret=0;
	ret=copy_to_user(buf,&val,count);
	if(ret<0)
		return ret;
#endif
    return count;
}

static ssize_t ledkey_write (struct file *filp, const char *buf, size_t count, loff_t *f_pos)
{
	unsigned char val=0;
    printk( "call write -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
#if 1
	get_user(val, buf);
//	led_write_val(val);
#else
	int ret=0;
	ret=copy_from_user(&val,buf,count);
	if(ret<0)
		return ret;
#endif

	ledVal = val;
	led_write_val(ledVal);
    return count;
}
static long ledkey_ioctl (struct file *filp, unsigned int cmd, unsigned long arg)
{
    printk( "call ioctl -> cmd : %08X, arg : %08X \n", cmd, (unsigned int)arg );
    int err=0, size;

    if(_IOC_TYPE(cmd) != IOCTLTEST_MAGIC) return -EINVAL;
    if(_IOC_NR(cmd) >= IOCTLTEST_MAXNR ) return -EINVAL;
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
			kerneltimer_registertimer();
			break;
		case TIMER_STOP:
			kerneltimer_stoptimer();
			break;
		case TIMER_VALUE:
		{
			ledkey_data data;
			if (copy_from_user(&data, (void __user *)arg, sizeof(data)))
				return -EFAULT;
			timerVal = data.timer_val;
			break;
		}
    }
    return 0;
}
static int ledkey_release (struct inode *inode, struct file *filp)
{
	keyDataStruct *pKeyData = (keyDataStruct *)filp->private_data;

	key_irq_deinit(pKeyData);
	if(timer_pending(&timerLed))
		del_timer_sync(&timerLed);

	if(pKeyData)
	{
		kfree(pKeyData);
		pKeyData = NULL;
	}
    printk( "call release \n" );
	module_put(THIS_MODULE);

	// 파일이 닫힐 때(close) 카운트를 다시 0으로
    atomic_dec(&ledkey_open_count);


    return 0;
}

static __poll_t ledkey_poll(struct file *filp, struct poll_table_struct *wait)
{
	unsigned int mask = 0;
	unsigned long flags;
	keyDataStruct *pKeyData = filp->private_data;
	if(wait->_key & POLLIN)
		poll_wait(filp, &WaitQueue_Read, wait);

	spin_lock_irqsave(&keyLock, flags);
	if(pKeyData->keyNum != 0)
		mask |= POLLIN | POLLRDNORM;
	spin_unlock_irqrestore(&keyLock, flags);

	return mask;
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
//	timer_setup(&timerLed, kerneltimer_func, 0);
//	result = key_irq_init();
//	if(result < 0)
//		return result;
    led_write_val(0xff);
	timer_setup(&timerLed, kerneltimer_func, 0);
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
	if(timer_pending(&timerLed))
		del_timer_sync(&timerLed);
	led_write_val(0);
//	key_irq_deinit();
	ledkey_deinit();
    unregister_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME );
}
module_init(ledkeydev_init);
module_exit(ledkeydev_exit);

MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("test moudle");
MODULE_LICENSE("Dual BSD/GPL");
