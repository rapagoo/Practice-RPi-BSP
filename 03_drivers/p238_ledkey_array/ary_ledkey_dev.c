#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>          
#include <linux/errno.h>       
#include <linux/types.h>       
#include <linux/fcntl.h>       
#include <linux/io.h>

#define   CALL_DEV_NAME            "ledkey_dev"
#define   CALL_DEV_MAJOR            230      

#define NUM_LEDS 8
// 라즈베리파이 4 기준 BCM2711 GPIO Base Address (Peripheral Base: 0xFE000000 + GPIO Offset: 0x200000)
#define BCM2711_GPIO_BASE 0xFE200000

// 가상 주소 매핑 포인터
static void __iomem *gpio_base;

/*
 * GPIO 레지스터 오프셋 정의
 * GPFSEL0 ~ 5: 핀 방향 설정 (Function Select)
 * GPSET0     : 출력 HIGH (LED ON)
 * GPCLR0     : 출력 LOW (LED OFF)
 * GPLEV0     : 입력 레벨 읽기 (Key 상태 확인)
 */
#define GPFSEL(x)   (gpio_base + ((x) / 10) * 4)
#define GPSET(x)    (gpio_base + 0x1c + ((x) / 32) * 4)
#define GPCLR(x)    (gpio_base + 0x28 + ((x) / 32) * 4)
#define GPLEV(x)    (gpio_base + 0x34 + ((x) / 32) * 4)

// 사용할 핀 번호 정의 (Led: BCM 6~13, Key: BCM 16~23)
static const int led_pins[NUM_LEDS] = { 6, 7, 8, 9, 10, 11, 12, 13 };
static const int key_pins[NUM_LEDS] = { 16, 17, 18, 19, 20, 21, 22, 23 };

// GPIO 핀 모드 설정 함수 (0: Input, 1: Output)
static void gpio_direction_config(int pin, int dir)
{
    int reg_index = pin / 10;
    int bit_shift = (pin % 10) * 3;
    unsigned int val;

    val = ioread32(gpio_base + (reg_index * 4));
    if (dir == 1) { // Output
        val &= ~(7 << bit_shift);
        val |= (1 << bit_shift);
    } else { // Input
        val &= ~(7 << bit_shift);
    }
    iowrite32(val, gpio_base + (reg_index * 4));
}

// LED 제어 함수 (val의 각 비트에 따라 켜고 끄기)
static void led_write_val(unsigned char val)
{
    int i;
    for (i = 0; i < NUM_LEDS; i++) {
        int pin = led_pins[i];
        if ((val >> i) & 0x01) {
            iowrite32(1 << pin, GPSET(pin)); // LED ON
        } else {
            iowrite32(1 << pin, GPCLR(pin)); // LED OFF
        }
    }
}

// 키 입력 상태 읽기 함수 (8개 키의 상태를 8비트 값으로 조합)
static unsigned char key_read_val(void)
{
    unsigned char key_val = 0;
    int i;

    for (i = 0; i < NUM_LEDS; i++) {
        int pin = key_pins[i];
        unsigned int reg_val = ioread32(GPLEV(pin));
        if (reg_val & (1 << pin)) {
            key_val |= (1 << i);
        }
    }
    return key_val;
}

static int ledkey_init(void)
{
	int i;
	int ret = 0;
	// 1. 물리 GPIO 메모리 주소를 가상 주소로 매핑 (4KB)
//    gpio_base = ioremap(BCM2711_GPIO_BASE, 0xF0);
    gpio_base = ioremap(BCM2711_GPIO_BASE, SZ_4K);
    if (!gpio_base) {
		printk(KERN_ERR "Failed to remap GPIO memory\n");
        return -ENOMEM;
    }

    // 2. LED 핀들을 출력 모드로 설정
    for (i = 0; i < NUM_LEDS; i++) {
        gpio_direction_config(led_pins[i], 1); // Output
        iowrite32(1 << led_pins[i], GPCLR(led_pins[i])); // 초기값 OFF (LOW)
    }

    // 3. Key 핀들을 입력 모드로 설정
    for (i = 0; i < NUM_LEDS; i++) {
        gpio_direction_config(key_pins[i], 0); // Input
    }
	return ret;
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
	int ret=0;
	unsigned char val;
	unsigned char kbuff[8];
    printk( "call read -> buf : %08X, count : %08X \n", (unsigned int)buf, count );
	val = key_read_val();
	for(int i=0;i<NUM_LEDS;i++)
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
