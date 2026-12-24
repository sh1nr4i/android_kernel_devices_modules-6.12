// SPDX-License-Identifier: GPL-2.0
/*
 * Awinic AW862XX / AW8622X LRA Haptic Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Matches dtbo_a fragment@26 awinic_haptic@58 on i2c6:
 *   compatible = "awinic,haptic_nv"
 *   reg = <0x58>
 *   reset-gpio = <&pio 159 0>
 *   irq-gpio = <&pio 14 0>
 *   aw8622x_vib_f0_pre = <0x92e> (2350 = 235.0 Hz)
 */

#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/hrtimer.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/kstrtox.h>
#include <linux/leds.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

/* AW8622x / AW86214 common registers */
#define AW862XX_REG_ID		0x00
#define AW862XX_REG_SYSST	0x01
#define AW862XX_REG_SYSINT	0x02
#define AW862XX_REG_SYSINTM	0x03
#define AW862XX_REG_PLAYCFG2	0x07
#define AW862XX_REG_PLAYCFG3	0x08
#define AW862XX_REG_PLAYCFG4	0x09
#define AW862XX_REG_GLBCFG4	0x0E
#define AW862XX_REG_CONTCFG1	0x18
#define AW862XX_REG_CONTCFG5	0x1C
#define AW862XX_REG_CONTCFG6	0x1D
#define AW862XX_REG_CONTCFG7	0x1E
#define AW862XX_REG_CONTCFG13	0x24
#define AW862XX_REG_SRST	0x00

/* Known AW862xx chip IDs (reg 0x00) */
#define AW8624_CHIPID		0x24
#define AW86214_CHIPID		0x01
#define AW86223_CHIPID		0x00
#define AW86224_5_CHIPID	0x02

/* Reg 0x08 PLAYCFG3 play modes */
#define AW862XX_PLAY_MODE_MASK	0x03
#define AW862XX_PLAY_MODE_CONT	0x02
#define AW862XX_PLAY_MODE_RAM	0x00
#define AW862XX_PLAY_MODE_RTP	0x01

/* Reg 0x09 PLAYCFG4 */
#define AW862XX_PLAYCFG4_GO	BIT(0)
#define AW862XX_PLAYCFG4_STOP	BIT(1)

/* Reg 0x00 software reset value */
#define AW862XX_SOFT_RESET	0xAA

struct aw862xx_haptic {
	struct i2c_client *client;
	struct device *dev;
	struct led_classdev vib_dev;
	struct mutex lock;
	struct hrtimer timer;
	struct work_struct vib_work;

	int reset_gpio;
	int irq_gpio;
	int irq;
	u8 chip_id;
	u32 f0_pre;
	u32 gain;
	u32 duration_ms;
	bool activate;
};

static int aw_reg_read(struct aw862xx_haptic *aw, u8 reg, u8 *val)
{
	int ret = i2c_smbus_read_byte_data(aw->client, reg);

	if (ret < 0)
		return ret;
	*val = (u8)ret;
	return 0;
}

static int aw_reg_write(struct aw862xx_haptic *aw, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(aw->client, reg, val);
}

static int aw_reg_update(struct aw862xx_haptic *aw, u8 reg, u8 mask, u8 val)
{
	u8 cur = 0;
	int ret;

	ret = aw_reg_read(aw, reg, &cur);
	if (ret)
		return ret;
	cur = (cur & ~mask) | (val & mask);
	return aw_reg_write(aw, reg, cur);
}

static void aw_hw_reset(struct aw862xx_haptic *aw)
{
	struct gpio_desc *rst;

	if (!gpio_is_valid(aw->reset_gpio))
		return;
	rst = gpio_to_desc(aw->reset_gpio);
	if (!rst)
		return;

	gpiod_set_raw_value_cansleep(rst, 0);
	usleep_range(1000, 2000);
	gpiod_set_raw_value_cansleep(rst, 1);
	usleep_range(8000, 9000);
}

static int aw_read_chipid(struct aw862xx_haptic *aw)
{
	int i, ret;
	u8 id = 0;

	for (i = 0; i < 5; i++) {
		ret = aw_reg_read(aw, AW862XX_REG_ID, &id);
		if (ret == 0) {
			aw->chip_id = id;
			return 0;
		}
		usleep_range(2000, 3000);
	}
	return ret;
}

static void aw_haptic_stop(struct aw862xx_haptic *aw)
{
	aw_reg_write(aw, AW862XX_REG_PLAYCFG4, AW862XX_PLAYCFG4_STOP);
	aw->activate = false;
}

static void aw_haptic_play_go(struct aw862xx_haptic *aw, u32 duration_ms)
{
	aw_haptic_stop(aw);
	aw_reg_write(aw, AW862XX_REG_PLAYCFG2, (u8)aw->gain);
	aw_reg_update(aw, AW862XX_REG_PLAYCFG3,
		      AW862XX_PLAY_MODE_MASK, AW862XX_PLAY_MODE_CONT);
	aw_reg_write(aw, AW862XX_REG_PLAYCFG4, AW862XX_PLAYCFG4_GO);
	aw->activate = true;

	hrtimer_start(&aw->timer, ms_to_ktime(duration_ms), HRTIMER_MODE_REL);
}

static enum hrtimer_restart aw_timer_func(struct hrtimer *timer)
{
	struct aw862xx_haptic *aw = container_of(timer, struct aw862xx_haptic, timer);

	schedule_work(&aw->vib_work);
	return HRTIMER_NORESTART;
}

static void aw_vib_work(struct work_struct *work)
{
	struct aw862xx_haptic *aw = container_of(work, struct aw862xx_haptic, vib_work);

	mutex_lock(&aw->lock);
	aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
}

static void aw_vib_brightness_set(struct led_classdev *cdev,
				  enum led_brightness val)
{
	struct aw862xx_haptic *aw = container_of(cdev, struct aw862xx_haptic, vib_dev);

	mutex_lock(&aw->lock);
	hrtimer_cancel(&aw->timer);
	if (val > 0)
		aw_haptic_play_go(aw, aw->duration_ms ? aw->duration_ms : 50);
	else
		aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
}

/* ---------------- Sysfs ---------------- */

static ssize_t activate_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", aw->activate);
}

static ssize_t activate_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;
	mutex_lock(&aw->lock);
	hrtimer_cancel(&aw->timer);
	if (val)
		aw_haptic_play_go(aw, aw->duration_ms ? aw->duration_ms : 50);
	else
		aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(activate);

static ssize_t duration_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", aw->duration_ms);
}

static ssize_t duration_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;
	aw->duration_ms = val;
	return count;
}
static DEVICE_ATTR_RW(duration);

static ssize_t gain_show(struct device *dev,
			 struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%02x\n", aw->gain);
}

static ssize_t gain_store(struct device *dev,
			  struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;
	aw->gain = min(val, 0xFFU);
	return count;
}
static DEVICE_ATTR_RW(gain);

static ssize_t chip_id_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%02x\n", aw->chip_id);
}
static DEVICE_ATTR_RO(chip_id);

static struct attribute *aw_attrs[] = {
	&dev_attr_activate.attr,
	&dev_attr_duration.attr,
	&dev_attr_gain.attr,
	&dev_attr_chip_id.attr,
	NULL,
};

static const struct attribute_group aw_attr_group = {
	.attrs = aw_attrs,
};

/* ---------------- Probe / Remove ---------------- */

static int aw_i2c_probe(struct i2c_client *client)
{
	struct aw862xx_haptic *aw;
	struct device_node *np = client->dev.of_node;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	aw = devm_kzalloc(&client->dev, sizeof(*aw), GFP_KERNEL);
	if (!aw)
		return -ENOMEM;

	aw->client = client;
	aw->dev = &client->dev;
	aw->gain = 0x80;
	aw->duration_ms = 50;
	aw->f0_pre = 2350;
	mutex_init(&aw->lock);
	INIT_WORK(&aw->vib_work, aw_vib_work);
	hrtimer_init(&aw->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	aw->timer.function = aw_timer_func;
	i2c_set_clientdata(client, aw);

	if (np) {
		aw->reset_gpio = of_get_named_gpio(np, "reset-gpio", 0);
		aw->irq_gpio = of_get_named_gpio(np, "irq-gpio", 0);
		of_property_read_u32(np, "aw8622x_vib_f0_pre", &aw->f0_pre);
	} else {
		aw->reset_gpio = -1;
		aw->irq_gpio = -1;
	}

	if (gpio_is_valid(aw->reset_gpio)) {
		ret = devm_gpio_request_one(aw->dev, aw->reset_gpio,
					    GPIOF_OUT_INIT_HIGH, "aw_rst");
		if (ret)
			dev_warn(aw->dev, "request reset gpio %d failed: %d\n",
				 aw->reset_gpio, ret);
		aw_hw_reset(aw);
	}

	if (gpio_is_valid(aw->irq_gpio)) {
		ret = devm_gpio_request_one(aw->dev, aw->irq_gpio,
					    GPIOF_IN, "aw_irq");
		if (ret)
			dev_warn(aw->dev, "request irq gpio %d failed: %d\n",
				 aw->irq_gpio, ret);
	}

	ret = aw_read_chipid(aw);
	if (ret)
		return dev_err_probe(aw->dev, ret, "read_chipid failed\n");

	dev_info(aw->dev, "AW862xx haptic detected: chip_id=0x%02x f0_pre=%u\n",
		 aw->chip_id, aw->f0_pre);

	aw->vib_dev.name = "vibrator";
	aw->vib_dev.brightness_set = aw_vib_brightness_set;
	aw->vib_dev.max_brightness = 255;
	ret = devm_led_classdev_register(aw->dev, &aw->vib_dev);
	if (ret)
		dev_warn(aw->dev, "led_classdev_register failed: %d\n", ret);

	ret = sysfs_create_group(&aw->dev->kobj, &aw_attr_group);
	if (ret)
		dev_warn(aw->dev, "sysfs_create_group failed: %d\n", ret);

	return 0;
}

static void aw_i2c_remove(struct i2c_client *client)
{
	struct aw862xx_haptic *aw = i2c_get_clientdata(client);

	if (!aw)
		return;
	hrtimer_cancel(&aw->timer);
	cancel_work_sync(&aw->vib_work);
	aw_haptic_stop(aw);
	sysfs_remove_group(&aw->dev->kobj, &aw_attr_group);
}

static const struct i2c_device_id aw_i2c_id[] = {
	{ "haptic_nv", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, aw_i2c_id);

static const struct of_device_id aw_of_match[] = {
	{ .compatible = "awinic,haptic_nv" },
	{ }
};
MODULE_DEVICE_TABLE(of, aw_of_match);

static struct i2c_driver aw_i2c_driver = {
	.probe = aw_i2c_probe,
	.remove = aw_i2c_remove,
	.id_table = aw_i2c_id,
	.driver = {
		.name = "haptic_nv",
		.of_match_table = aw_of_match,
	},
};

module_i2c_driver(aw_i2c_driver);

MODULE_DESCRIPTION("AWINIC AW862xx Haptic Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
