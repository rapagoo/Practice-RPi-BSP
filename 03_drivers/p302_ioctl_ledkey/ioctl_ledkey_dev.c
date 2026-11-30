#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>          
#include <linux/errno.h>       
#include <linux/types.h>       
#include <linux/fcntl.h>       
#include "ioctl_test.h"

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230      

extern int ledkey_init(void);
extern void ledkey_deinit(void);
extern void led_write_val(unsigned char);
extern unsigned char key_read_val(void);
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
    printk( "call read -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
	val = key_read_val();

#if 1
//	printk("read() val : %d\n",val);
	put_user(val,buf);
    printk( "call read -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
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
//    printk( "call write -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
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

static int key_read(unsigned long arg,int size)
{
    int ret=0;
    ioctl_test_info ctrl_info;

    ret = key_read_val();
    if(ret<0)
            return ret;
    ctrl_info.size = 1;
    ctrl_info.buff[0]=ret;  
    ret=copy_to_user((void*)arg,(void*)&ctrl_info,size);

    return ret;
}
static int led_write(unsigned long arg,int size)
{
    int ret=0;
    ioctl_test_info ctrl_info;

    ret = copy_from_user((void *)&ctrl_info,(void *)arg,size);
    if (ret != 0) {
        return ret;
    }
    if(ctrl_info.size == 1)
        led_write_val(ctrl_info.buff[0]);
    return 0;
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
        if(!err) return err;
    }
	switch(cmd)
    {
        case IOCTLTEST_LEDKEYINIT:
			err = ledkey_init();
            if(err < 0)
                return err;
            break;
        case IOCTLTEST_LEDKEYFREE:
			ledkey_deinit();
            break;
        case IOCTLTEST_LEDON:
			led_write_val(0xff);
            break;
        case IOCTLTEST_LEDOFF:
			led_write_val(0x00);
            break;
        case IOCTLTEST_GETSTATE:
            return key_read_val();
        case IOCTLTEST_READ:
            err=key_read(arg,size);
            if(err<0)
                return err;
            break;
        case IOCTLTEST_WRITE:
            err=led_write(arg,size);
            if(err<0)
                return err;
           break;
        case IOCTLTEST_WRITE_READ:
            err=led_write(arg,size);
            if(err<0)
                return err;
            err=key_read(arg,size);
            if(err<0)
                return err;
            break;
    }
    return 0;
}
static int ledkey_release (struct inode *inode, struct file *filp)
{
    printk( "call release \n" );
	ledkey_deinit();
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
//	ledkey_init();
//  led_write_val(0xff);

    result = register_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME, &ledkey_fops);
    if (result < 0) return result;
    return 0;
}
static void ledkeydev_exit(void)
{
    printk( "call ledkey_exit \n" );    
//	led_write_val(0);
    unregister_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME );
}
module_init(ledkeydev_init);
module_exit(ledkeydev_exit);

MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("test moudle");
MODULE_LICENSE("Dual BSD/GPL");
