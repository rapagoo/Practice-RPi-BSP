#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/gpio.h>
#define GPIOCNT 8
#define LEDOFF 0
static int gpioLed[GPIOCNT] = {518,519,520,521,522,523,524,525};
static int gpioKey[GPIOCNT] = {528,529,530,531,532,533,534,535};
static int gpioLedInit(void);
static void gpioLedSet(long);
static void gpioLedFree(void);
static int gpioKeyInit(void);
static int gpioKeyGet(void);
static void gpioKeyFree(void);
long sys_mysyscall(long val) //val : 0x00 ~ 0xff
{
		int ret=0;
		ret = gpioLedInit();
		if(ret<0) return ret;
		gpioLedSet(val);
		gpioLedFree();

		ret=gpioKeyInit();
		if(ret<0) return ret;
		ret=gpioKeyGet();
		gpioKeyFree();
		return ret;
}
static int gpioLedInit(void)
{
		int ret=0;
		char gpioName[10];
		for(int i=0;i<GPIOCNT;++i)
		{
				sprintf(gpioName, "led%d", i);
				ret=gpio_request(gpioLed[i],gpioName);
				if(ret < 0)
				{
						printk("Failed request gpio%d error\n",gpioLed[i]);
						return ret;
				}
				ret=gpio_direction_output(gpioLed[i],LEDOFF);
				if(ret < 0)
				{
						printk("Failed direction gpio%d error\n",gpioLed[i]);
						return ret;
				}
		}
		return ret;
}
static void gpioLedSet(long val)
{
		for(int i=0;i<GPIOCNT;++i)
		{
				gpio_set_value(gpioLed[i],(val>>i)&0x1);
		}
}
static void gpioLedFree(void)
{
		for(int i=0;i<GPIOCNT;++i)
		{
				gpio_free(gpioLed[i]);
		}
}
static int gpioKeyInit(void)
{
		int ret=0;
		char gpioName[10];
		for(int i=0;i<GPIOCNT;++i)
		{
				sprintf(gpioName, "Key%d", i);
				ret=gpio_request(gpioKey[i],gpioName);
				if(ret < 0)
				{
						printk("Failed request gpio%d error\n",gpioKey[i]);
						return ret;
				}
				ret=gpio_direction_input(gpioKey[i]);
				if(ret < 0)
				{
						printk("Failed direction gpio%d error\n",gpioKey[i]);
						return ret;
				}
		}
		return ret;
}
static int gpioKeyGet(void)
{
		int keyData=0;
		for(int i=0;i<GPIOCNT;++i)
		{
				keyData |= gpio_get_value(gpioKey[i])<<i;
		}
		return keyData;
}
static void gpioKeyFree(void)
{
		for(int i=0;i<GPIOCNT;++i)
		{
				gpio_free(gpioKey[i]);
		}
}
