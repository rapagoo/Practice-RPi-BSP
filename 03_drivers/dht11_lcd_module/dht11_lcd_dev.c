#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/gpio.h>
#include <linux/delay.h>
#include <linux/ktime.h>
#include <linux/irqflags.h>
#include <linux/workqueue.h>
#include <linux/mutex.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/moduleparam.h>

#define DHT11_DEV_NAME "dht11"
#define LCD_COLS 16

/* BCM GPIO4 -> gpiochip base 512 + 4 */
static int gpio = 516;
module_param(gpio, int, 0444);
MODULE_PARM_DESC(gpio, "DHT11 data GPIO number (default 516 = BCM GPIO4)");

static int interval_ms = 2000;
module_param(interval_ms, int, 0444);
MODULE_PARM_DESC(interval_ms, "Sampling period in ms (>= 1000)");

extern void textlcd_set_pos(int row, int column);
extern void textlcd_write(const char *p, int len);

struct dht11_data {
	int temp_int;
	int temp_dec;
	int humi_int;
	int humi_dec;
	bool valid;
	unsigned int err_cnt;
};

static struct dht11_data dht11;
static DEFINE_MUTEX(dht11_lock);
static struct delayed_work dht11_work;

static int dht11_wait_level(int level, int timeout_us)
{
	ktime_t start = ktime_get();

	while (gpio_get_value(gpio) != level) {
		if (ktime_us_delta(ktime_get(), start) > timeout_us)
			return -ETIMEDOUT;
		ndelay(500);
	}
	return (int)ktime_us_delta(ktime_get(), start);
}

static int dht11_read_raw(u8 data[5])
{
	unsigned long flags;
	int i, t, ret = 0;

	memset(data, 0, 5);

	gpio_direction_output(gpio, 0);
	msleep(20);

	local_irq_save(flags);
	gpio_direction_input(gpio);

	if (dht11_wait_level(0, 100) < 0) { ret = -EIO; goto out; }
	if (dht11_wait_level(1, 100) < 0) { ret = -EIO; goto out; }
	if (dht11_wait_level(0, 100) < 0) { ret = -EIO; goto out; }

	for (i = 0; i < 40; i++) {
		if (dht11_wait_level(1, 80) < 0) { ret = -EIO; goto out; }
		t = dht11_wait_level(0, 100);
		if (t < 0) { ret = -EIO; goto out; }
		data[i / 8] <<= 1;
		if (t > 40)
			data[i / 8] |= 1;
	}
out:
	local_irq_restore(flags);

	if (ret)
		return ret;
	if (((data[0] + data[1] + data[2] + data[3]) & 0xff) != data[4])
		return -EBADMSG;
	return 0;
}

static void dht11_lcd_show(const struct dht11_data *d)
{
	char line[LCD_COLS + 1];
	int len;

	if (d->valid) {
		len = scnprintf(line, sizeof(line), "Temp: %d.%d C", d->temp_int, d->temp_dec);
		textlcd_set_pos(0, 0);
		textlcd_write(line, len);
		len = scnprintf(line, sizeof(line), "Humi: %d.%d %%", d->humi_int, d->humi_dec);
		textlcd_set_pos(1, 0);
		textlcd_write(line, len);
	} else {
		len = scnprintf(line, sizeof(line), "DHT11 GPIO%d", gpio - 512);
		textlcd_set_pos(0, 0);
		textlcd_write(line, len);
		len = scnprintf(line, sizeof(line), "Read error %u", d->err_cnt);
		textlcd_set_pos(1, 0);
		textlcd_write(line, len);
	}
}

static void dht11_work_func(struct work_struct *work)
{
	u8 raw[5];
	int ret;
	struct dht11_data snap;

	ret = dht11_read_raw(raw);

	mutex_lock(&dht11_lock);
	if (ret == 0) {
		dht11.humi_int = raw[0];
		dht11.humi_dec = raw[1] % 10;
		dht11.temp_int = (raw[3] & 0x80) ? -raw[2] : raw[2];
		dht11.temp_dec = (raw[3] & 0x7f) % 10;
		dht11.valid = true;
		dht11.err_cnt = 0;
	} else {
		dht11.err_cnt++;
		pr_debug("dht11: read failed (%d)\n", ret);
		if (dht11.err_cnt >= 5)
			dht11.valid = false;
	}
	snap = dht11;
	mutex_unlock(&dht11_lock);

	if (ret == 0 || !snap.valid)
		dht11_lcd_show(&snap);

	schedule_delayed_work(&dht11_work, msecs_to_jiffies(interval_ms));
}

static ssize_t dht11_read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos)
{
	char kbuf[64];
	int len;

	mutex_lock(&dht11_lock);
	if (dht11.valid)
		len = scnprintf(kbuf, sizeof(kbuf), "temp=%d.%d humi=%d.%d\n",
				dht11.temp_int, dht11.temp_dec,
				dht11.humi_int, dht11.humi_dec);
	else
		len = scnprintf(kbuf, sizeof(kbuf), "error\n");
	mutex_unlock(&dht11_lock);

	return simple_read_from_buffer(buf, count, f_pos, kbuf, len);
}

static const struct file_operations dht11_fops = {
	.owner = THIS_MODULE,
	.read  = dht11_read,
	.llseek = default_llseek,
};

static struct miscdevice dht11_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = DHT11_DEV_NAME,
	.fops  = &dht11_fops,
	.mode  = 0444,
};

static int dht11_lcd_init(void)
{
	int ret;

	if (interval_ms < 1000)
		interval_ms = 1000;

	ret = gpio_request(gpio, "dht11");
	if (ret < 0) {
		pr_err("dht11: gpio_request(%d) failed: %d\n", gpio, ret);
		return ret;
	}
	gpio_direction_output(gpio, 1);

	ret = misc_register(&dht11_misc);
	if (ret < 0) {
		pr_err("dht11: misc_register failed: %d\n", ret);
		gpio_free(gpio);
		return ret;
	}

	textlcd_set_pos(0, 0);
	textlcd_write("DHT11 starting", 14);
	textlcd_set_pos(1, 0);
	textlcd_write("", 0);

	INIT_DELAYED_WORK(&dht11_work, dht11_work_func);
	schedule_delayed_work(&dht11_work, msecs_to_jiffies(1000));

	pr_info("dht11: loaded (gpio %d, interval %d ms, /dev/%s)\n",
		gpio, interval_ms, DHT11_DEV_NAME);
	return 0;
}

static void dht11_lcd_exit(void)
{
	cancel_delayed_work_sync(&dht11_work);
	misc_deregister(&dht11_misc);
	gpio_free(gpio);
	pr_info("dht11: unloaded\n");
}

module_init(dht11_lcd_init);
module_exit(dht11_lcd_exit);

MODULE_AUTHOR("KCCI AIOT");
MODULE_DESCRIPTION("DHT11 temperature/humidity driver with text LCD output");
MODULE_LICENSE("Dual BSD/GPL");
MODULE_SOFTDEP("pre: textlcd_dev");
