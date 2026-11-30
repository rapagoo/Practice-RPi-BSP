#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/gpio.h>
#include <linux/irq.h>
#include <linux/interrupt.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include "ledkey_mod.h"

// 라즈베리파이 4 기준 BCM2711 GPIO Base Address (Peripheral Base: 0xFE000000 + GPIO Offset: 0x200000)
#define BCM2711_GPIO_BASE 0xFE200000
#define BCM2711_GPIO_BASE_NUM 512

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
	
DEFINE_SPINLOCK(keyLock);
DECLARE_WAIT_QUEUE_HEAD(WaitQueue_Read);  //대기큐 변수 선언 및 초기화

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
void led_write_val(unsigned char val)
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
unsigned char key_read_val(void)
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

int ledkey_init(void)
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

static irqreturn_t key_isr(int irqNum, void *data)
{

	int i;
	unsigned long flags;
	keyDataStruct *pKeyData = (keyDataStruct *)data;
	spin_lock_irqsave(&keyLock, flags);
	for(i=0; i<NUM_LEDS; i++)
	{
		if(irqNum == pKeyData->irqKey[i])
		{
			pKeyData->keyNum = i+1;
			break;
		}
	}
	spin_unlock_irqrestore(&keyLock, flags);

	pr_info("call key_isr() keyNum:%d(%d)\n",pKeyData->keyNum,irqNum);

	wake_up_interruptible(&WaitQueue_Read);
	return IRQ_HANDLED; 
}

int key_irq_init(keyDataStruct * pKeyData)
{
	int ret = 0;
	char *irqName[NUM_LEDS] = {"irqKey0","irqKey1","irqKey2","irqKey3", \
							   "irqKey4","irqKey5","irqKey6","irqKey7"};
	for(int i=0;i<NUM_LEDS;i++)
	{
	    ret = gpio_to_irq(BCM2711_GPIO_BASE_NUM + key_pins[i]);	
		if(ret < 0)
		{
			pr_err("Failed gpio_to_irq() gpio%d error\n",key_pins[i]);
			goto err;
		}
		pKeyData->irqKey[i] = ret;

		ret = request_irq(pKeyData->irqKey[i], key_isr, IRQF_TRIGGER_RISING, irqName[i], pKeyData);
		if(ret < 0)
		{
			pr_err("Failed request_irq() irq%d error\n",pKeyData->irqKey[i]);
			goto err;
		}
		continue;
err:
		while(--i >= 0)
			free_irq(pKeyData->irqKey[i],pKeyData);
		return ret;
	}
	return 0;
}

void key_irq_deinit(keyDataStruct* pKeyData)
{
	for(int i=0;i<NUM_LEDS;i++)
		free_irq(pKeyData->irqKey[i],pKeyData);
}

void ledkey_deinit(void)
{
    if (gpio_base) {
        iounmap(gpio_base);
        gpio_base = NULL;
    }
}
