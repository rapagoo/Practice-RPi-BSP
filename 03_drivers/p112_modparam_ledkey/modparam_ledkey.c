#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/moduleparam.h>

static int led = 0;
static bool key = false;

module_param(led, int, 0);
module_param(key, bool, 0);
#define NUM_LEDS 8
#define BCM2711_GPIO_BASE 0xFE200000

static void __iomem *gpio_base;

#define GPFSEL(x) (gpio_base + ((x) / 10) * 4)
#define GPSET(x) (gpio_base+0x1c+((x)/32)*4)
#define GPCLR(x) (gpio_base+0x28+((x)/32)*4)
#define GPLEV(x) (gpio_base+0x34+((x)/32)*4)

static const int led_pins[NUM_LEDS] = {6,7,8,9,10,11,12,13};
static const int key_pins[NUM_LEDS] = {16,17,18,19,20,21,22,23};

static void gpio_direction_config(int pin, int dir)
{
	int reg_index = pin / 10;
	int bit_shift = (pin % 10) * 3;
	unsigned int val;

	val = ioread32(gpio_base + (reg_index * 4));
	if (dir==1) {
		val &= ~(7 << bit_shift);
		val |= (1 << bit_shift);
	} else {
		val &= ~(7 << bit_shift);
	}
	iowrite32(val, gpio_base + (reg_index * 4));
}

static void led_write_val(unsigned char val)
{
	int i;
	for (i=0;i<NUM_LEDS;i++) {
		int pin = led_pins[i];
		if((val >> i) & 0x01) {
			iowrite32(1 << pin, GPSET(pin));
		} else {
			iowrite32(1 << pin, GPCLR(pin));
		}
	}
}

static unsigned char key_read_val(void)
{
	unsigned char key_val = 0;
	int i;

	for (i=0;i<NUM_LEDS;i++) {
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
	gpio_base = ioremap(BCM2711_GPIO_BASE, SZ_4K);
	if (!gpio_base) {
		printk(KERN_ERR "Failed to remap GPIO memory\n");
		return -ENOMEM;
	}

	for (i=0;i<NUM_LEDS;i++) {
		gpio_direction_config(led_pins[i], 1);
		iowrite32(1 << led_pins[i], GPCLR(led_pins[i]));
	}

	for (i=0;i<NUM_LEDS;i++) {
		gpio_direction_config(key_pins[i], 0);
	}
	return ret;
}

static int hello_init(void)
{
	int val=0;

	ledkey_init();

	led_write_val(led);
	if (key) {
		val = key_read_val();
		printk(KERN_INFO "Hello, world(key:%#04x)\n", (unsigned int)val);
	}

	return 0;
}

static void hello_exit(void)
{
	unsigned long val = 0;
	led_write_val(val);
	printk(KERN_INFO "Goodbye, world(led:%#04x)\n", (unsigned int)val);
}

module_init(hello_init);
module_exit(hello_exit);

MODULE_AUTHOR("KCCI_AIOT");
MODULE_DESCRIPTION("ledkey test module");
MODULE_LICENSE("GPL");
