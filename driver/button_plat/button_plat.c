#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>
#include <linux/input.h>
#include <linux/jiffies.h>

struct button_dev {
    struct gpio_desc *gpio;
    int irq;
    struct input_dev *input;
    unsigned int keycode;
    unsigned long last_jiffies;
    int last_state;
};

/*
 * 顺序和 DT 里 button-gpios 一致：
 *   第 0 个 -> KEY_F1（拍照）
 *   第 1 个 -> KEY_F2（切分辨率）
 */
static const unsigned int button_keycodes[] = {
    KEY_F1,
    KEY_F2,
};

/*
 * 两个关键点：
 *
 * 1) Linux 上电后 jiffies 初值是 -300*HZ（约 5 分钟后才回绕到 0）。
 *    原实现里 last_jiffies 初始为 0，按下沿判断
 *        time_before(jiffies, last_jiffies + 20ms)
 *    在前 5 分钟恒为真，于是每次按下都被当成"还在去抖窗口内"丢掉；
 *    等 jiffies 回绕之后才恢复。这就是"上电几分钟内按键没反应"的原因。
 *    现在 probe 时把 last_jiffies 初始化成当前 jiffies。
 *
 * 2) 不能只按下降沿就无脑上报 press：按住 0.5 秒再松时，松开沿
 *    （以及机械抖动）会被当成新的按下，出现"按一次切两回"。
 *    所以这里仍读取 GPIO 电平，用 last_state 区分按下/松开；
 *    只有电平真的变化才上报。
 */
static irqreturn_t button_irq(int irq, void *data)
{
    struct button_dev *b = data;
    int pressed;

    /* gpiod_get_value() 是逻辑值：GPIO_ACTIVE_LOW 时按下 = 1 */
    pressed = gpiod_get_value(b->gpio);
    if (pressed < 0)
        return IRQ_HANDLED;

    if (pressed == b->last_state)
        return IRQ_HANDLED;

    /* 只在按下沿去抖，松开沿不丢 */
    if (pressed &&
        time_before(jiffies, b->last_jiffies + msecs_to_jiffies(20)))
        return IRQ_HANDLED;

    b->last_jiffies = jiffies;
    b->last_state = pressed;

    input_report_key(b->input, b->keycode, pressed);
    input_sync(b->input);

    return IRQ_HANDLED;
}

static int button_probe(struct platform_device *pdev)
{
    struct input_dev *input;
    int i;
    int ret;

    /* 一个 input 设备，带两个键 */
	/** 分配一块由 pdev->dev 管理的输入设备空间 **/
    input = devm_input_allocate_device(&pdev->dev);
    if (!input)
        return -ENOMEM;

    input->name = "lc-button";

    for (i = 0; i < ARRAY_SIZE(button_keycodes); i++)
		/** 使这一个输入设备支持多个触发事件 **/
        input_set_capability(input, EV_KEY, button_keycodes[i]);	
    ret = input_register_device(input);
    if (ret)
        return ret;

    /* 每个 GPIO 一个中断，共用同一个 input 设备 */
    for (i = 0; i < ARRAY_SIZE(button_keycodes); i++) {
        struct button_dev *b;

		/** 分配一块由 pdev->dev 管理的 struct button_dev 空间 **/
        b = devm_kzalloc(&pdev->dev, sizeof(*b), GFP_KERNEL);
        if (!b)
            return -ENOMEM;

		/** 根据设备树中信息往这个 struct button_dev            结构体里填入各种信息 **/
        b->gpio = devm_gpiod_get_index(&pdev->dev, "button", i, GPIOD_IN);
        if (IS_ERR(b->gpio))
            return PTR_ERR(b->gpio);

        b->irq = gpiod_to_irq(b->gpio);
        if (b->irq < 0)
            return b->irq;

        b->input = input;
        b->keycode = button_keycodes[i];
        /*
         * 关键：初始化为当前 jiffies。若初始为 0，在 jiffies 回绕前的
         * 约 5 分钟内，所有按下都会被上面的 time_before() 当成去抖丢掉。
         */
        b->last_jiffies = jiffies;

		/** 注册 GPIO 中断处理函数 **/
        ret = devm_request_irq(&pdev->dev, b->irq, button_irq,
                               IRQF_TRIGGER_FALLING | IRQF_TRIGGER_RISING,
                               "lc-button", b);
        if (ret)
            return ret;

        pr_info("button: %d irq=%d key=%u\n", i, b->irq, b->keycode);
    }

    return 0;
}

static const struct of_device_id button_of_match[] = {
    { .compatible = "linuxcamera,button" },
    { }
};
MODULE_DEVICE_TABLE(of, button_of_match);

static struct platform_driver button_driver = {
    .probe = button_probe,
    .driver = {
        .name = "lc-button",
        .of_match_table = button_of_match,
    },
};
module_platform_driver(button_driver);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("LinuxCamera platform button driver");
