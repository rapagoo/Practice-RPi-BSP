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

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230      

extern spinlock_t keyLock;
extern unsigned long flags;
extern struct wait_queue_head WaitQueue_Read;
// 드라이버가 열려있는지 상태를 나타내는 동기화  변수 (초기값: 0)
static atomic_t ledkey_open_count = ATOMIC_INIT(0);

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

	int result = key_irq_init(pKeyData);
	if(result < 0)
		return result;

	filp->private_data = pKeyData;
    return 0;
}
static ssize_t ledkey_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
	unsigned char val;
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
	led_write_val(val);
#else
	int ret=0;
	ret=copy_from_user(&val,buf,count);
	if(ret<0)
		return ret;
#endif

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
	keyDataStruct *pKeyData = (keyDataStruct *)filp->private_data;

	key_irq_deinit(pKeyData);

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
//	result = key_irq_init();
//	if(result < 0)
//		return result;
    led_write_val(0xff);

    result = register_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME, &ledkey_fops);
    if (result < 0) 
		return result;
    return 0;
}
static void ledkeydev_exit(void)
{
    printk( "call ledkey_exit \n" );    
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
