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

struct timespec64 ts;
struct tm tm_val;
struct task_struct * kthread;
int d[4];
int dotDigitNum = 0;   //bot blink digit num
int dotBlinkFlag = 0;  //bot blink on/off
int data = 1;

//int fnd_sel[] = {24,25,26,27 }; 
//int fnd_data[] = {6,7,8,9,10,11,12,13 };

int fnd_sel[] = {536,537,538,539 }; 
int fnd_data[] = {518,519,520,521,522,523,524,525};

static int timerVal = 50; //f=100HZ, T=1/100, 50*10ms=500ms
struct timer_list timerFnd;
static void kerneltimer_func(struct timer_list *t);
static void kerneltimer_registertimer(unsigned long timeover);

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
			fnd_pos(i, 0);
//			fnd_num(d[(ARRAY_SIZE(fnd_sel) - 1) - i]);
			dotFlag=(i==dotDigitNum)?1:0;
			fnd_num(d[(ARRAY_SIZE(fnd_sel) - 1) - i],dotFlag);
//			msleep(1);
			usleep_range(1000,1100); //100usec
		}
	}while(!kthread_should_stop());

	return 0;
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

static void kerneltimer_registertimer(unsigned long timeover)
{
    timerFnd.expires = get_jiffies_64() + timeover; // 1/HZ *100 = 10ms * 100 = 1sec
    timer_setup(&timerFnd,kerneltimer_func,0);
    add_timer(&timerFnd);
}
static void kerneltimer_func(struct timer_list *t)
{
	// 현재 실시간(Wall-clock) 시간 가져오기
	ktime_get_real_ts64(&ts);
	// 초 단위 값을 Y-M-D H:M:S 구조체(struct tm)로 변환 (UTC 기준)
	time64_to_tm(ts.tv_sec, 9*3600, &tm_val);
	// 출력 예시
	pr_info("Current time: %04ld-%02d-%02d %02d:%02d:%02d\n",
    tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
    tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec);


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
		if(data == 2) //min:sec
		{
			d[3] = tm_val.tm_min/10;
			d[2] = tm_val.tm_min%10;
			d[1] = tm_val.tm_sec/10;
			d[0] = tm_val.tm_sec%10;
			dotDigitNum = 1;
		}
		if(data == 3) //mon:day
		{
			d[3] = (tm_val.tm_mon+1)/10;
			d[2] = (tm_val.tm_mon+1)%10;
			d[1] = tm_val.tm_mday/10;
			d[0] = tm_val.tm_mday%10;
			dotDigitNum = 1;
		}
		if(data == 4) //year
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
};

static struct miscdevice drv_hw_fnd_driver = 
{
	.minor = MISC_DYNAMIC_MINOR,
	.name = "fnd_dev",
	.fops = &drv_hw_fnd_fops,
};

static int drv_hw_fnd_init(void)
{
	int i, ret;

	kerneltimer_registertimer(timerVal);   //1Sec

	for (i = 0; i < ARRAY_SIZE(fnd_sel); ++i) {
		ret = gpio_request(fnd_sel[i], "gpio fnd select");
		if(ret) {
			printk("#### FAILED Request gpio %d. error : %d \n", fnd_sel[i], ret);
			printk("Please execute the udoo_unexport_gpio module \n");
		} else {
			gpio_direction_output(fnd_sel[i], 1);
		}
	}

	for (i = 0; i < ARRAY_SIZE(fnd_data); ++i) {
		ret = gpio_request(fnd_data[i], "gpio fnd data");
		if(ret) {
			printk("#### FAILED Request gpio %d. error : %d \n", fnd_data[i], ret);
		} else {
			gpio_direction_output(fnd_data[i], 0);
		}
	}

	if(ret){
		return ret;
	}

	kthread = kthread_run(fnd_thread, 0, "fnd_thread");
	if (IS_ERR(kthread)) {
		printk("#### FAILED kthread_run\n");
		return PTR_ERR(kthread);
	}

	return misc_register(&drv_hw_fnd_driver);
}

static void drv_hw_fnd_exit(void)
{
	int i;

	kthread_stop(kthread);
	if(timer_pending(&timerFnd))
    	del_timer(&timerFnd);


	for (i = 0; i < ARRAY_SIZE(fnd_sel); ++i) {
		gpio_set_value(fnd_sel[i], 1);
		gpio_free(fnd_sel[i]);
	}

	for (i = 0; i < ARRAY_SIZE(fnd_data); ++i) {
		gpio_free(fnd_data[i]);
	}

	misc_deregister(&drv_hw_fnd_driver);
	
}

module_init(drv_hw_fnd_init);
module_exit(drv_hw_fnd_exit);

MODULE_AUTHOR("KCCI AIOT");
MODULE_DESCRIPTION("fnd_clock_drv");
MODULE_LICENSE("Dual BSD/GPL");
