#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>          
#include <linux/errno.h>       
#include <linux/types.h>       
#include <linux/fcntl.h>       

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230      

extern int ledkey_init(void);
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
	int ret=0;
	unsigned char val;
	unsigned char kbuff[8];
    printk( "call read -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
	val = key_read_val();
	for(int i=0;i<count;i++)
		kbuff[i] =  (val >> i) & 0x01;

#if 0
//	printk("read() val : %d\n",val);
	for(int i=0;i<count;i++)
		put_user(kbuff[i],buf+i);
#else
	ret=copy_to_user(buf,kbuff,count);
	if(ret<0)
		return ret;
#endif
    return count;
}

static ssize_t ledkey_write (struct file *filp, const char *buf, size_t count, loff_t *f_pos)
{
	int ret=0;
	unsigned char val=0;
	unsigned char kbuff[8];
    printk( "call write -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
//	led_write_val(*buf);
#if 0
//	get_user(val, buf);
//	led_write_val(val);
	for(int i=0;i<count;i++)
        get_user(buff[i],buf+i);
#else
	ret=copy_from_user(kbuff,buf,count);
	if(ret<0)
		return ret;
#endif

	for(int i=0;i<count;i++)
        val |= kbuff[i] << i;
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
    .llseek   = ledkey_llseek,   
    .release  = ledkey_release,  
};
static int ledkeydev_init(void)
{
    int result;
    printk( "call ledkey_init \n" );    
	ledkey_init();
    led_write_val(0xff);

    result = register_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME, &ledkey_fops);
    if (result < 0) return result;
    return 0;
}
static void ledkeydev_exit(void)
{
    printk( "call ledkey_exit \n" );    
	led_write_val(0);
    unregister_chrdev( CALL_DEV_MAJOR, CALL_DEV_NAME );
}
module_init(ledkeydev_init);
module_exit(ledkeydev_exit);

MODULE_AUTHOR("KCCI-AIOT");
MODULE_DESCRIPTION("test moudle");
MODULE_LICENSE("Dual BSD/GPL");
