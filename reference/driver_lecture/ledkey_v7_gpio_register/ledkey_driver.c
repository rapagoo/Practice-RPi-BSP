#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/io.h>
#include <linux/delay.h>

#include <linux/cdev.h> 
#include <linux/device.h>

#define DEVICE_NAME "ledkey"
#define DEVICE_MAJOR 230  // 고정 메이저 번호 (시스템 상황에 맞게 조절 가능)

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

// 사용할 핀 번호 정의 (LED: BCM 6~13, Key: BCM 16~23)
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

// 파일 오퍼레이션: write (CLI 앱에서 LED 제어 값 전달)
static ssize_t ledkey_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    unsigned char val;

    if (count == 0)
        return -EINVAL;

    if (copy_from_user(&val, buf, 1))
        return -EFAULT;

    led_write_val(val);
    return count;
}

// 파일 오퍼레이션: read (CLI 앱에서 키 입력 상태 읽기)
static ssize_t ledkey_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    unsigned char key_val;

    key_val = key_read_val();

    if (copy_to_user(buf, &key_val, 1))
        return -EFAULT;

    return 1;
}

static int ledkey_open(struct inode *inode, struct file *file)
{
    pr_info("Traditional LED-Key Device Opened\n");
    return 0;
}

static int ledkey_release(struct inode *inode, struct file *file)
{
    pr_info("Traditional LED-Key Device Closed\n");
    return 0;
}

// 정통적 캐릭터 디바이스 파일 오퍼레이션 구조체
static const struct file_operations ledkey_fops = {
    .owner   = THIS_MODULE,
    .write   = ledkey_write,
    .read    = ledkey_read,
    .open    = ledkey_open,
    .release = ledkey_release,
};


static dev_t dev_num;
static struct cdev ledkey_cdev;
static struct class *ledkey_class;
static void regi_chrdev(void)
{
// 1. 메이저 번호 동적 할당
    alloc_chrdev_region(&dev_num, 0, 1, "ledkey");

    // 2. cdev 구조체 초기화 및 커널에 등록
    cdev_init(&ledkey_cdev, &ledkey_fops);
    cdev_add(&ledkey_cdev, dev_num, 1);

    // 3. sysfs 클래스 생성 (udev가 인식할 수 있도록)
    ledkey_class = class_create("ledkey_class"); // 구형 커널은 class_create(THIS_MODULE, "name")

    // 4. /dev/ 디렉터리에 장치 파일 자동 생성 (예: /dev/ledkey)
    device_create(ledkey_class, NULL, dev_num, NULL, DEVICE_NAME);
}
static void unregi_chrdev(void)
{
    // 역순으로 안전하게 해제
    device_destroy(ledkey_class, dev_num);
    class_destroy(ledkey_class);
    cdev_del(&ledkey_cdev);
    unregister_chrdev_region(dev_num, 1);
}

// 모듈 초기화 함수 (__init)
static int __init ledkey_init(void)
{
    int i;
//    int ret;

    pr_info("LED-Key Traditional Driver Init Start\n");

    // 1. 캐릭터 디바이스 메이저 번호 등록 (레거시 방식)
/*    ret = register_chrdev(DEVICE_MAJOR, DEVICE_NAME, &ledkey_fops);
    if (ret < 0) {
        pr_err("Failed to register character device major %d\n", DEVICE_MAJOR);
        return ret;
    }
*/
    regi_chrdev();

    // 2. 물리 GPIO 메모리 주소를 가상 주소로 매핑 (4KB)
    gpio_base = ioremap(BCM2711_GPIO_BASE, 0xF0);
    if (!gpio_base) {
        pr_err("Failed to remap GPIO memory\n");
//        unregister_chrdev(DEVICE_MAJOR, DEVICE_NAME);
        unregister_chrdev_region(dev_num, 1);
        return -ENOMEM;
    }

    // 3. LED 핀들을 출력 모드로 설정
    for (i = 0; i < NUM_LEDS; i++) {
        gpio_direction_config(led_pins[i], 1); // Output
        iowrite32(1 << led_pins[i], GPCLR(led_pins[i])); // 초기값 OFF (LOW)
    }

    // 4. Key 핀들을 입력 모드로 설정
    for (i = 0; i < NUM_LEDS; i++) {
        gpio_direction_config(key_pins[i], 0); // Input
    }

    pr_info("LED-Key Traditional Driver Loaded (Major: %d)\n", DEVICE_MAJOR);
    return 0;
}

// 모듈 제거 함수 (__exit)
static void __exit ledkey_exit(void)
{
    // 매핑 해제
    if (gpio_base) {
        iounmap(gpio_base);
    }
    // 캐릭터 디바이스 등록 해제
    //unregister_chrdev(DEVICE_MAJOR, DEVICE_NAME);
    unregi_chrdev();
    pr_info("LED-Key Traditional Driver Unloaded\n");
}

module_init(ledkey_init);
module_exit(ledkey_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Developer");
MODULE_DESCRIPTION("Traditional Character Device Driver for LED & Keys with Direct I/O");
MODULE_VERSION("1.6");
