#include <vsprintf.h>
#include <command.h>
#include <asm/io.h>

#define BCM2711_GPIO_GPFSEL0 0xFE200000
#define BCM2711_GPIO_GPFSEL1 0xFE200004
#define BCM2711_GPIO_GPFSEL2 0xFE200008
#define BCM2711_GPIO_GPSET0 0xFE20001C
#define BCM2711_GPIO_GPCLR0 0xFE200028
#define BCM2711_GPIO_GPLEV0 0xFE200034

#define GPIO6_9_SIG_OUTPUT 0x09240000
//#define GPIO10_13_SIG_OUTPUT 0x00012249 //txd,rxd
#define GPIO10_13_SIG_OUTPUT 0x00000249 

void led_init(void)
{
		//read-modify-write
		unsigned long temp;
		temp = readl(BCM2711_GPIO_GPFSEL0);
		temp = temp & ~(0xfff << 18);
		temp = temp | GPIO6_9_SIG_OUTPUT;
		writel(temp,BCM2711_GPIO_GPFSEL0);
		temp = readl(BCM2711_GPIO_GPFSEL1);
		temp = temp & ~0xfff;
		temp = temp | GPIO10_13_SIG_OUTPUT;
		writel(temp,BCM2711_GPIO_GPFSEL1);
		temp = readl(BCM2711_GPIO_GPFSEL2);
		temp = temp & ~0xfff;
		writel(temp, BCM2711_GPIO_GPFSEL2);
}
void led_write(unsigned long led_data)
{
		writel(0x3fc0, BCM2711_GPIO_GPCLR0);
		led_data = led_data << 6;
		writel(led_data, BCM2711_GPIO_GPSET0);
}
void key_read(unsigned long *key_data)
{
		unsigned long val;
		val = readl(BCM2711_GPIO_GPLEV0);
		*key_data = (val >> 16) & 0xff;
}
static int do_KCCI_LED(struct cmd_tbl *cmdtp,int flag, int argc, char *const argv[])
{
		unsigned long led_data;
		unsigned long prev = 0x0;
		unsigned long key_data;
		if(argc != 2)
		{
				cmd_usage(cmdtp);
				return 1;
		}
		printf("*LED TEST START\n");
		led_init();
		led_data=simple_strtoul(argv[1],NULL,16);
		led_write(led_data);
		while(true)
		{
				key_read(&key_data);
				if(prev != key_data && key_data != 0)
				{
						led_write(key_data);
						printf("0:1:2:3:4:5:6:7\n");
						for(int i=0;i<8;++i)
						{
								if((key_data >> i)&0x1) printf("O");
								else printf("X");
								if(i!=7)printf(":");
						}
						printf("\n");
				}
				prev = key_data;
				if((key_data & 0x80) != 0) break;
		}
		printf("*LED TEST END(key : 0x%02x)\n\n ",(unsigned int)key_data);
		return 0;
}
U_BOOT_CMD(
				led,2,0,do_KCCI_LED,
				"kcci LED Test.",
				"number - Input argument is only one.(led [0x00~0xff])\n");
