#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/interrupt.h>  // 인터럽트 관련
#include <linux/wait.h>       // Wait Queue 관련
#include <linux/sched.h>
#include <linux/poll.h>       // Poll 관련

#define NUM_LEDS 8
#define DEVICE_NAME "multi_ledkey"
#define GPIO_BASE 528

//키 읽기: cat /sys/class/multi_ledkey/multi_ledkey/key
//LED 쓰기:echo 0xff | sudo tee /sys/class/multi_ledkey/multi_ledkey/led

struct multi_ledkey_data {
    struct gpio_desc *leds[NUM_LEDS];
    struct gpio_desc *keys[NUM_LEDS];
    int key_irqs[NUM_LEDS];
    int gpios[NUM_LEDS];
    
    unsigned char current_key_val; // 최신 키 상태
    int key_pressed_flag;          // 키 입력 여부 플래그 (Wake-up 조건용)
    
    wait_queue_head_t wq;          // 블록킹 I/O를 위한 대기 큐
    
    dev_t devt;
    struct cdev cdev;
    struct class *ledkey_class;
    struct device *ledkey_device;
};

// 드라이버 전역 데이터 포인터 (probe 시 설정)
static struct multi_ledkey_data *g_ledkey_data;

/*
 * GPIO 인터럽트 서비스 루틴 (ISR)
 */
static irqreturn_t multi_ledkey_isr(int irq, void *dev_id)
{
	struct multi_ledkey_data *data = dev_id;
//    unsigned char key_val = 0;
    int i;
    int matched_gpio = -1;

    // 1. 전달받은 irq 번호와 일치하는 인덱스(키 핀) 찾기
    for (i = 0; i < NUM_LEDS; i++) {
        if (data->key_irqs[i] == irq) {
            matched_gpio = data->gpios[i];
            break;
        }
    }

    if (matched_gpio < 0)
        return IRQ_NONE; // 우리 디바이스의 인터럽트가 아님

    pr_info("Interrupt received: IRQ %d, matched GPIO %d\n", irq, matched_gpio);

    // 2. GPIO 상태 읽기 또는 키 처리 로직 수행
    // 예: gpio_get_value(matched_gpio) 등을 통해 상태 확인

    data->current_key_val = matched_gpio - GPIO_BASE + 1; //key 1~8
    data->key_pressed_flag = 1; // 키 입력 발생 표시

    // 대기 중인 프로세스(read 또는 poll 대기자) 깨우기
    wake_up_interruptible(&data->wq);

    return IRQ_HANDLED;
}

// CLI 앱에서 write() 호출 시 (LED 제어)
static ssize_t multi_ledkey_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_ledkey_data *data = g_ledkey_data;
    unsigned char val;
    int i;

    if (!data || count == 0)
        return -EINVAL;

    if (copy_from_user(&val, buf, 1))
        return -EFAULT;

    for (i = 0; i < NUM_LEDS; i++) {
        int state = (val >> i) & 0x01;
        gpiod_set_value(data->leds[i], state);
    }

    return count;
}

// CLI 앱에서 read() 호출 시 (블록킹 I/O 적용)
static ssize_t multi_ledkey_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    struct multi_ledkey_data *data = g_ledkey_data;

    if (!data)
        return -ENODEV;

    // 논블로킹 모드(O_NONBLOCK)가 설정되어 있고 키가 안 눌렸다면 즉시 -EAGAIN 리턴
    if (file->f_flags & O_NONBLOCK) {
        if (!data->key_pressed_flag)
            return -EAGAIN;
    } else {
        // 블로킹 모드: 키 입력(flag == 1)이 발생할 때까지 대기 큐에서 대기 (Sleep)
        if (wait_event_interruptible(data->wq, data->key_pressed_flag != 0))
            return -ERESTARTSYS; // 시그널에 의해 인터럽트된 경우
    }

    // 사용자 공간으로 최신 키 값 전달
    if (copy_to_user(buf, &data->current_key_val, 1))
        return -EFAULT;

    // 읽었으므로 플래그 초기화 (다음 입력을 위해)
    data->key_pressed_flag = 0;

    return 1;
}

// 입출력 다중화 (Poll 구현)
static __poll_t multi_ledkey_poll(struct file *file, struct poll_table_struct *wait)
{
    struct multi_ledkey_data *data = g_ledkey_data;
    __poll_t mask = 0;

    if (!data)
        return 0;

    // 대기 큐 등록 (애플리케이션이 poll/select를 호출하면 대기 큐에 등록됨)
    poll_wait(file, &data->wq, wait);

    // 키가 눌려 플래그가 설정되었다면 읽기 준비 완료(EPOLLIN) 신호 전달
    if (data->key_pressed_flag) {
        mask |= EPOLLIN | EPOLLRDNORM;
    }

    return mask;
}

// sysfs 읽기 (cat /sys/class/multi_ledkey/multi_ledkey/key)
static ssize_t key_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    struct multi_ledkey_data *data = g_ledkey_data;

    if (!data)
        return -ENODEV;

    // 현재 키 상태를 문자열로 변환하여 사용자에게 전달
    return sprintf(buf, "0x%02X\n", data->current_key_val);
}
static DEVICE_ATTR_RO(key); // 읽기 전용 속성 정의 (key_show 함수 연결)

// sysfs 쓰기 (echo 0x0F > /sys/class/multi_ledkey/multi_ledkey/led)
static ssize_t led_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    struct multi_ledkey_data *data = g_ledkey_data;
    unsigned int val;
    int i;

    // 문자열로 전달된 값을 숫자로 파싱
    if (sscanf(buf, "%x", &val) != 1)
        return -EINVAL;

    // LED 제어 수행
    for (i = 0; i < NUM_LEDS; i++) {
        int state = (val >> i) & 0x01;
        gpiod_set_value(data->leds[i], state);
    }

    return count;
}
static DEVICE_ATTR_WO(led); // 쓰기 전용 속성 정의 (led_store 함수 연결)

static struct attribute *multi_ledkey_attrs[] = {
    &dev_attr_key.attr,
    &dev_attr_led.attr,
    NULL,
};

static const struct attribute_group multi_ledkey_attr_group = {
    .attrs = multi_ledkey_attrs,
};

static int multi_ledkey_open(struct inode *inode, struct file *file)
{
    return 0;
}

static int multi_ledkey_release(struct inode *inode, struct file *file)
{
    return 0;
}

static const struct file_operations multi_ledkey_fops = {
    .owner   = THIS_MODULE,
    .write   = multi_ledkey_write,
    .read    = multi_ledkey_read,
    .poll    = multi_ledkey_poll, // poll 추가
    .open    = multi_ledkey_open,
    .release = multi_ledkey_release,
};

static int multi_ledkey_probe(struct platform_device *pdev)
{
    struct device *dev = &pdev->dev;
    struct multi_ledkey_data *data;
    int i, ret;

    dev_info(dev, "Multi-LED & Keys Interrupt/Block Driver Probe Start\n");

    data = devm_kzalloc(dev, sizeof(struct multi_ledkey_data), GFP_KERNEL);
    if (!data)
        return -ENOMEM;

    // 초기화
    init_waitqueue_head(&data->wq);
    data->key_pressed_flag = 0;
    data->current_key_val = 0;

    // 1. Device Tree로부터 "leds" GPIO 가져오기 (출력 모드)
    for (i = 0; i < NUM_LEDS; i++) {
        data->leds[i] = devm_gpiod_get_index(dev, "leds", i, GPIOD_OUT_LOW);
        if (IS_ERR(data->leds[i])) {
            dev_err(dev, "Failed to get LED GPIO index %d\n", i);
            return PTR_ERR(data->leds[i]);
        }
    }

    // 2. Device Tree로부터 "keys" GPIO 가져오기 및 인터럽트 등록
    for (i = 0; i < NUM_LEDS; i++) {
        data->keys[i] = devm_gpiod_get_index(dev, "keys", i, GPIOD_IN);
        if (IS_ERR(data->keys[i])) {
            dev_err(dev, "Failed to get Key GPIO index %d\n", i);
            return PTR_ERR(data->keys[i]);
        }

		data->gpios[i] = desc_to_gpio(data->keys[i]);
        // GPIO를 IRQ 번호로 변환
        data->key_irqs[i] = gpiod_to_irq(data->keys[i]);
        if (data->key_irqs[i] < 0) {
            dev_err(dev, "Failed to get IRQ for key index %d\n", i);
            return data->key_irqs[i];
        }

        // 인터럽트 요청 (양방향 에지 트리거)
        ret = devm_request_irq(dev, data->key_irqs[i], multi_ledkey_isr,
                               IRQF_TRIGGER_RISING,
                               DEVICE_NAME, data);
        if (ret) {
            dev_err(dev, "Failed to request IRQ %d\n", data->key_irqs[i]);
            return ret;
        }
    }

    // 3. 캐릭터 디바이스 메이저/마이너 번호 동적 할당
    ret = alloc_chrdev_region(&data->devt, 0, 1, DEVICE_NAME);
    if (ret < 0) {
        dev_err(dev, "Failed to allocate chrdev region\n");
        return ret;
    }

    // 4. cdev 구조체 초기화 및 등록
    cdev_init(&data->cdev, &multi_ledkey_fops);
    data->cdev.owner = THIS_MODULE;
    ret = cdev_add(&data->cdev, data->devt, 1);
    if (ret < 0) {
        dev_err(dev, "Failed to add cdev\n");
        goto unregister_chrdev;
    }

    // 5. udev가 자동으로 /dev/multi_ledkey 노드를 생성할 수 있도록 클래스 및 디바이스 생성
    data->ledkey_class = class_create(DEVICE_NAME);
    if (IS_ERR(data->ledkey_class)) {
        ret = PTR_ERR(data->ledkey_class);
        dev_err(dev, "Failed to create class\n");
        goto del_cdev;
    }

    data->ledkey_device = device_create(data->ledkey_class, NULL, data->devt, NULL, DEVICE_NAME);
    if (IS_ERR(data->ledkey_device)) {
        ret = PTR_ERR(data->ledkey_device);
        dev_err(dev, "Failed to create device\n");
        goto destroy_class;
    }
	// sysfs 속성 그룹 생성 (/sys/class/multi_ledkey/multi_ledkey/ 아래에 파일 생성)
    ret = sysfs_create_group(&data->ledkey_device->kobj, &multi_ledkey_attr_group);
    if (ret) {
        dev_err(dev, "Failed to create sysfs group\n");
        // 에러 처리 및 앞서 생성한 자원 해제 코드로 이동
    }

    platform_set_drvdata(pdev, data);
    g_ledkey_data = data;

    dev_info(dev, "Multi-LED & Keys Interrupt/Block Driver Probe Success (/dev/%s)\n", DEVICE_NAME);
    return 0;

destroy_class:
    class_destroy(data->ledkey_class);
del_cdev:
    cdev_del(&data->cdev);
unregister_chrdev:
    unregister_chrdev_region(data->devt, 1);
    return ret;
}

static void multi_ledkey_remove(struct platform_device *pdev)
{
    struct multi_ledkey_data *data = platform_get_drvdata(pdev);

    if (data) {
		// sysfs 그룹 제거
        if (data->ledkey_device)
            sysfs_remove_group(&data->ledkey_device->kobj, &multi_ledkey_attr_group);
        device_destroy(data->ledkey_class, data->devt);
        class_destroy(data->ledkey_class);
        cdev_del(&data->cdev);
        unregister_chrdev_region(data->devt, 1);
        g_ledkey_data = NULL;
    }
    dev_info(&pdev->dev, "Multi-LED & Keys Interrupt/Block Driver Removed\n");
}

static const struct of_device_id multi_ledkey_dt_match[] = {
    { .compatible = "kcci,multi-ledkey", },
    { },
};
MODULE_DEVICE_TABLE(of, multi_ledkey_dt_match);

static struct platform_driver multi_ledkey_driver = {
    .probe = multi_ledkey_probe,
    .remove = multi_ledkey_remove,
    .driver = {
        .name = "multi-ledkey-driver",
        .of_match_table = multi_ledkey_dt_match,
    },
};

static int __init multi_ledkey_init(void)
{
    return platform_driver_register(&multi_ledkey_driver);
}
module_init(multi_ledkey_init);

static void __exit multi_ledkey_exit(void)
{
    platform_driver_unregister(&multi_ledkey_driver);
}
module_exit(multi_ledkey_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KCCI");
MODULE_DESCRIPTION("Character Device Driver with IRQ, Blocking I/O, and Poll for Multi-LED & Keys");
MODULE_VERSION("1.0");
