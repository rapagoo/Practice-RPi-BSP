#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
	
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/mutex.h>
#include <asm/uaccess.h>

#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/time.h>
#include <linux/timekeeping.h>
#include <linux/gpio.h>
#include <linux/timer.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/poll.h>

#define   GPIOCNT 8
#define   DEBUG

static struct timespec64 ts;
static struct tm tm_val;
static struct task_struct * kthread;
static int d[4];
static int dotDigitNum = 0;   //bot blink digit num
static int dotBlinkFlag = 0;  //bot blink on/off
static int data = 1;

//int fnd_sel[] = {24,25,26,27 }; 
//int fnd_data[] = {6,7,8,9,10,11,12,13 };

static int fnd_sel[] = {536,537,538,539 }; 
static int fnd_data[] = {518,519,520,521,522,523,524,525};
static int gpioKey[GPIOCNT] = {528,529,530,531,532,533,534,535};

static int timerVal = 50; //f=100HZ, T=1/100, 50*10ms=500ms
struct timer_list timerFnd;
static void kerneltimer_func(struct timer_list *t);
static void kerneltimer_registertimer(unsigned long timeover);

static int irqKey[GPIOCNT]={0};
static int keyNum=0;
DECLARE_WAIT_QUEUE_HEAD(WaitQueue_Read);
DEFINE_SPINLOCK(keyLock);
static unsigned long flags;

char num[10] = {
	0x3f, 	//0
	0x06, 	//1
	0x5b, 	//2
	0x4f, 	//3
	0x66, 	//4
	0x6d, 	//5
	0x7d, 	//6
	0x27, 	//7
	0x7f, 	//8
	0x6f  	//9
};

static inline void fnd_pos(int pos, int enable){
	gpio_set_value(fnd_sel[pos], enable);
}

static inline void fnd_num(int n,int dotFlag) {
	int i;
	unsigned char dotFont;
	dotFont = dotBlinkFlag?0x80:0x00;	
	for(i = 0; i < ARRAY_SIZE(fnd_data); ++i){
		gpio_set_value(fnd_data[i], ((dotFlag?(num[n]|dotFont):num[n]) & (0x01 << i)) != 0);
	}
}

static int fnd_thread(void * p) {
	int i;
	int dotFlag = 0;

	do{
		for(i = 0; i < ARRAY_SIZE(fnd_sel); ++i){
			fnd_pos((i == 0) ? (ARRAY_SIZE(fnd_sel) - 1) : i - 1, 1);
			if(data <= 4)
				fnd_pos(i, 0);
			else if(data ==5)
				fnd_pos(i, 1);
  
//			fnd_num(d[(ARRAY_SIZE(fnd_sel) - 1) - i]);
			dotFlag=(i==dotDigitNum)?1:0;
			fnd_num(d[(ARRAY_SIZE(fnd_sel) - 1) - i],dotFlag);
//			msleep(1);
			usleep_range(100,150); //100usec
		}
	}while(!kthread_should_stop());

	return 0;
}

static ssize_t drv_hw_fnd_read(struct file *filp, char *buf, size_t count, loff_t *f_pos)
{
    int key=0;
//  char key = (char)gpioKeyGet();
    if(!(filp->f_flags & O_NONBLOCK))  //BLOCK 모드를 Open
    {
        wait_event_interruptible(WaitQueue_Read,keyNum);
    }

    spin_lock_irqsave(&keyLock, flags);
    if(keyNum != 0)
    {
        key = (char)keyNum;
        keyNum = 0;
    }
    spin_unlock_irqrestore(&keyLock, flags);
#if 1
    put_user(key,buf);
#else
    int ret = copy_to_user(buf,&key,sizeof(key));
    if(ret < 0)
        return ret;
#endif
#ifdef DEBUG
    printk( "call read -> key :  %#04X , count : %d\n", (unsigned int)key, count);
#endif
    return count;
}

static ssize_t drv_hw_fnd_write(struct file * file, const char * buf, size_t length, loff_t * ofs)
{
//	int i;
	int ret;
//	int data;
//	char tmp[4 + 1];

	ret = copy_from_user(&data, buf, length);
//	snprintf(tmp, sizeof(tmp), "%04d", data);
//	printk("call drv_hw_fnd_write() %s\n",tmp);
	printk("call drv_hw_fnd_write() %d\n",data);

//	for(i = 0; i < ARRAY_SIZE(fnd_sel); ++i){
//		d[i] = tmp[(ARRAY_SIZE(fnd_sel) - 1) -i] - '0';
//	}


	return 0;
}

static __poll_t drv_hw_fnd_poll(struct file *filp, struct poll_table_struct *wait)
{
    unsigned int mask = 0;
    if(wait->_key & POLLIN)
    {
        poll_wait(filp, &WaitQueue_Read, wait);
    }
    spin_lock_irqsave(&keyLock, flags);
    if(keyNum > 0)
        mask = POLLIN | POLLRDNORM ;
    spin_unlock_irqrestore(&keyLock, flags);

    return mask;
}

static void kerneltimer_registertimer(unsigned long timeover)
{
    timerFnd.expires = get_jiffies_64() + timeover; // 1/HZ *100 = 10ms * 50 = 0.5Sec
    timer_setup(&timerFnd,kerneltimer_func,0);
    add_timer(&timerFnd);
}
static void kerneltimer_func(struct timer_list *t)
{
	// 현재 실시간(Wall-clock) 시간 가져오기
	ktime_get_real_ts64(&ts);
	// 초 단위 값을 Y-M-D H:M:S 구조체(struct tm)로 변환 (UTC 기준)
	time64_to_tm(ts.tv_sec, 9*3600, &tm_val); //KST 변환 9*3600
	// 출력 예시
#ifdef DEBUG_
  	 pr_info("Current time: %04ld-%02d-%02d %02d:%02d:%02d\n",
     tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
     tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec);
#endif

	dotBlinkFlag = !dotBlinkFlag;
	if(dotBlinkFlag)
	{
		if(data == 1) //hour:min
		{
			d[3] = tm_val.tm_hour/10;
			d[2] = tm_val.tm_hour%10;
			d[1] = tm_val.tm_min/10;
			d[0] = tm_val.tm_min%10;
			dotDigitNum = 1;
		}
		else if(data == 2) //min:sec
		{
			d[3] = tm_val.tm_min/10;
			d[2] = tm_val.tm_min%10;
			d[1] = tm_val.tm_sec/10;
			d[0] = tm_val.tm_sec%10;
			dotDigitNum = 1;
		}
		else if(data == 3) //mon:day
		{
			d[3] = (tm_val.tm_mon+1)/10;
			d[2] = (tm_val.tm_mon+1)%10;
			d[1] = tm_val.tm_mday/10;
			d[0] = tm_val.tm_mday%10;
			dotDigitNum = 1;
		}
		else if(data == 4) //year
		{
			d[3] = (tm_val.tm_year+1900)/1000;
			d[2] = ((tm_val.tm_year+1900)%1000)/100;
			d[1] = ((tm_val.tm_year+1900)%100)/10;
			d[0] = (tm_val.tm_year+1900)%10;
			dotDigitNum = 3;
		}
	}
    mod_timer(t,get_jiffies_64() + timerVal);
}

static struct file_operations drv_hw_fnd_fops = 
{
	.owner = THIS_MODULE,
	.write = drv_hw_fnd_write,
	.read = drv_hw_fnd_read,
	.poll = drv_hw_fnd_poll,
};

static struct miscdevice drv_hw_fnd_driver = 
{
	.minor = MISC_DYNAMIC_MINOR,
	.name = "fnd_dev",
	.fops = &drv_hw_fnd_fops,
};

static int gpioFndInit(void)
{
    int ret=0;
    char gpioName[10];

    for(int i=0;i<ARRAY_SIZE(fnd_data);i++)
    {
        sprintf(gpioName,"gpio%d",fnd_data[i]);
        ret=gpio_request(fnd_data[i],gpioName);
        if(ret < 0)
        {
            printk("Failed request gpio%d error\n",fnd_data[i]);
            return ret;
        }
        ret=gpio_direction_output(fnd_data[i],0);   //출력으로 설정 및 gpio low 출력
        if(ret < 0)
        {
            printk("Failed direction gpio%d error\n",fnd_data[i]);
            return ret;
        }
    }
    for(int i=0;i<ARRAY_SIZE(fnd_sel);i++)
    {
        sprintf(gpioName,"gpio%d",fnd_sel[i]);
        ret=gpio_request(fnd_sel[i],gpioName);
        if(ret < 0)
        {
            printk("Failed request gpio%d error\n",fnd_sel[i]);
            return ret;
        }
        ret=gpio_direction_output(fnd_sel[i],0);   //출력으로 설정 및 gpio low 출력
        if(ret < 0)
        {
            printk("Failed direction gpio%d error\n",fnd_sel[i]);
            return ret;
        }
    }
    return ret;
}

static void gpioFndFree(void)
{
    for(int i=0;i<ARRAY_SIZE(fnd_data);i++)
        gpio_free(fnd_data[i]);
    for(int i=0;i<ARRAY_SIZE(fnd_sel);i++)
	{
		gpio_set_value(fnd_sel[i], 1);	//fnd off
        gpio_free(fnd_sel[i]);
	}
}
static int gpioKeyInit(void)
{
    int ret=0;
    char gpioName[10];
    for(int i=0;i<ARRAY_SIZE(gpioKey);i++)
    {
        sprintf(gpioName,"key%d",gpioKey[i]);
        ret = gpio_request(gpioKey[i], gpioName);
        if(ret < 0) {
            printk("Failed Request gpio%d error\n", gpioKey[i]);
            return ret;
        }
        ret = gpio_direction_input(gpioKey[i]);
        if(ret < 0) {
            printk("Failed direction_output gpio%d error\n", gpioKey[i]);
            return ret;
        }
    }
    return ret;
}
static void gpioKeyFree(void)
{
    for(int i=0;i<ARRAY_SIZE(gpioKey);i++)
        gpio_free(gpioKey[i]);
}

static irqreturn_t keyIsr(int irq, void * udata)
{
    spin_lock_irqsave(&keyLock, flags);
    for(int i=0;i<ARRAY_SIZE(gpioKey);i++)
    {
        if(irq == irqKey[i])
        {
            keyNum = i+1;
			data = keyNum;
            break;
        }
    }
    spin_unlock_irqrestore(&keyLock, flags);
#ifdef DEBUG
    printk("call keyIsr() irqNum : %d, keyNum : %d\n",irq,keyNum);
#endif
    wake_up_interruptible(&WaitQueue_Read);
    return IRQ_HANDLED;
}

static int gpioKeyIrqInit(void)
{
	
	int result = 0;
    char *irqName[GPIOCNT]={"irqKey0","irqKey1","irqKey2","irqKey3","irqKey4","irqKey5","irqKey6","irqKey7"};
    for(int i=0;i<ARRAY_SIZE(irqKey);i++)
    {
        irqKey[i]  = gpio_to_irq(gpioKey[i]);
        if(irqKey[i] < 0)
        {
            printk("Failed gpio_to_irq() gpio%d error\n",gpioKey[i]);
            return irqKey[i];
        }
        result = request_irq(irqKey[i],keyIsr,IRQF_TRIGGER_RISING,irqName[i],NULL);
        if(result<0)
            return result;
    }
    return result;
}

static void gpioKeyIrqFree(void)
{
    for(int i=0;i<ARRAY_SIZE(irqKey);i++)
        free_irq(irqKey[i],NULL);
}

static int drv_hw_fnd_init(void)
{
	int ret=0;
	gpioFndInit();
	gpioKeyInit();
	gpioKeyIrqInit();

	kerneltimer_registertimer(timerVal);   //0.5Sec
	kthread = kthread_run(fnd_thread, 0, "fnd_thread");
	if (IS_ERR(kthread)) {
		printk("#### FAILED kthread_run\n");
		return PTR_ERR(kthread);
	}
	ret = misc_register(&drv_hw_fnd_driver);
	return ret;
}

static void drv_hw_fnd_exit(void)
{
	if(timer_pending(&timerFnd))
    	del_timer(&timerFnd);
	kthread_stop(kthread);
	gpioFndFree();
	gpioKeyIrqFree();
	gpioKeyFree();
	misc_deregister(&drv_hw_fnd_driver);
}

module_init(drv_hw_fnd_init);
module_exit(drv_hw_fnd_exit);

MODULE_AUTHOR("KCCI AIOT");
MODULE_DESCRIPTION("fnd_clock_drv");
MODULE_LICENSE("Dual BSD/GPL");
