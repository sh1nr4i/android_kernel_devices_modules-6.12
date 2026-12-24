// SPDX-License-Identifier: GPL-2.0
/*
 * FourSemi FS1599 / FS15XX Smart PA I2C Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Reverse-engineered from stock 5.10 snd-soc-fs1599.ko and dtbo_a fragment@23:
 *   - i2c3 @ 0x34 and 0x35, compatible = "foursemi,fs15xx"
 *   - 16-bit big-endian I2C register access
 *   - reg 0x03 = dev_id, reg 0x0e = status (0x0003 = ready)
 *   - reg 0x10 = sysctrl (0x0002 = reset, 0x0001 = init, 0x0000 = active)
 *   - reg 0x1f = access key (0xca91 unlock / 0x0000 lock)
 *   - reg 0x11 = PLL/amp control (0x00c0), reg 0xc0 = init ctrl
 */

#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/kstrtox.h>
#include <linux/list.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/slab.h>
#include <sound/soc.h>

#define FS15XX_REG_DEV_ID	0x03
#define FS15XX_REG_DIGCTRL	0x06
#define FS15XX_REG_STATUS	0x0E
#define FS15XX_REG_SYSCTRL	0x10
#define FS15XX_REG_AUDIOCTRL	0x11
#define FS15XX_REG_ACCKEY	0x1F
#define FS15XX_REG_PLLCTRL	0xC0

#define FS15XX_ACCKEY_UNLOCK	0xCA91
#define FS15XX_ACCKEY_LOCK	0x0000
#define FS15XX_READY_STATUS	0x0003

struct fs15xx_dev {
	struct list_head list;
	struct i2c_client *client;
	struct device *dev;
	struct mutex lock;
	int rst_gpio;
	int irq_gpio;
	u16 dev_id;
	bool amp_on;
	bool muted;
	u16 volume;
	u32 scene;
};

static DEFINE_MUTEX(fs15xx_list_lock);
static LIST_HEAD(fs15xx_dev_list);

static int fs15xx_reg_read(struct fs15xx_dev *fsm, u8 reg, u16 *val)
{
	u8 rx[2] = { 0 };
	struct i2c_msg msgs[2] = {
		{
			.addr = fsm->client->addr,
			.flags = 0,
			.len = 1,
			.buf = &reg,
		},
		{
			.addr = fsm->client->addr,
			.flags = I2C_M_RD,
			.len = 2,
			.buf = rx,
		},
	};
	int ret;

	ret = i2c_transfer(fsm->client->adapter, msgs, 2);
	if (ret != 2)
		return (ret < 0) ? ret : -EIO;

	*val = ((u16)rx[0] << 8) | rx[1];
	return 0;
}

static int fs15xx_reg_write(struct fs15xx_dev *fsm, u8 reg, u16 val)
{
	u8 tx[3] = { reg, (u8)(val >> 8), (u8)(val & 0xFF) };
	struct i2c_msg msg = {
		.addr = fsm->client->addr,
		.flags = 0,
		.len = 3,
		.buf = tx,
	};
	int ret;

	ret = i2c_transfer(fsm->client->adapter, &msg, 1);
	if (ret != 1)
		return (ret < 0) ? ret : -EIO;
	return 0;
}

static int fs15xx_reg_init(struct fs15xx_dev *fsm)
{
	int retry, ret;
	u16 stat = 0;

	for (retry = 0; retry < 5; retry++) {
		ret = fs15xx_reg_write(fsm, FS15XX_REG_SYSCTRL, 0x0002);
		if (ret)
			return ret;
		usleep_range(15000, 15500);

		ret = fs15xx_reg_write(fsm, FS15XX_REG_SYSCTRL, 0x0001);
		if (ret)
			return ret;

		ret = fs15xx_reg_read(fsm, FS15XX_REG_STATUS, &stat);
		if (ret)
			return ret;

		if (stat == FS15XX_READY_STATUS || stat == 0x0300) {
			dev_info(fsm->dev, "fs15xx@0x%02x ready (stat=0x%04x)\n",
				 fsm->client->addr, stat);
			return 0;
		}
	}

	dev_warn(fsm->dev, "fs15xx@0x%02x init timeout (stat=0x%04x)\n",
		 fsm->client->addr, stat);
	return 0;
}

static int fs15xx_start_up(struct fs15xx_dev *fsm)
{
	int ret = 0;

	mutex_lock(&fsm->lock);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_UNLOCK);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_PLLCTRL, 0x0010);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_SYSCTRL, 0x0000);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_AUDIOCTRL, 0x00C0);
	usleep_range(10000, 10500);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_PLLCTRL, 0x0000);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_LOCK);
	if (!ret)
		fsm->amp_on = true;
	mutex_unlock(&fsm->lock);
	return ret;
}

static int fs15xx_shut_down(struct fs15xx_dev *fsm)
{
	int ret = 0;

	mutex_lock(&fsm->lock);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_SYSCTRL, 0x0001);
	if (!ret)
		fsm->amp_on = false;
	mutex_unlock(&fsm->lock);
	return ret;
}

/* Exported helpers matching stock snd-soc-fs1599 API */
void fsm_speaker_onn(void)
{
	struct fs15xx_dev *fsm;

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list)
		fs15xx_start_up(fsm);
	mutex_unlock(&fs15xx_list_lock);
}
EXPORT_SYMBOL_GPL(fsm_speaker_onn);

void fsm_speaker_off(void)
{
	struct fs15xx_dev *fsm;

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list)
		fs15xx_shut_down(fsm);
	mutex_unlock(&fs15xx_list_lock);
}
EXPORT_SYMBOL_GPL(fsm_speaker_off);

/* ---------------- Sysfs ---------------- */

static ssize_t amp_enable_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct fs15xx_dev *fsm = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", fsm->amp_on);
}

static ssize_t amp_enable_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct fs15xx_dev *fsm = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	if (en)
		fs15xx_start_up(fsm);
	else
		fs15xx_shut_down(fsm);
	return count;
}
static DEVICE_ATTR_RW(amp_enable);

static ssize_t dev_id_show(struct device *dev,
			   struct device_attribute *attr, char *buf)
{
	struct fs15xx_dev *fsm = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%04x\n", fsm->dev_id);
}
static DEVICE_ATTR_RO(dev_id);

static ssize_t reg_dump_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct fs15xx_dev *fsm = dev_get_drvdata(dev);
	static const u8 regs[] = { 0x00, 0x03, 0x06, 0x0E, 0x10, 0x11, 0xC0 };
	int len = 0, i;

	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		u16 val = 0;
		int ret = fs15xx_reg_read(fsm, regs[i], &val);

		if (ret == 0)
			len += sysfs_emit_at(buf, len, "0x%02x = 0x%04x\n", regs[i], val);
		else
			len += sysfs_emit_at(buf, len, "0x%02x = ERR(%d)\n", regs[i], ret);
	}
	return len;
}
static DEVICE_ATTR_RO(reg_dump);

static struct attribute *fs15xx_attrs[] = {
	&dev_attr_amp_enable.attr,
	&dev_attr_dev_id.attr,
	&dev_attr_reg_dump.attr,
	NULL,
};

static const struct attribute_group fs15xx_attr_group = {
	.attrs = fs15xx_attrs,
};

/* ---------------- Probe / Remove ---------------- */

static int fs15xx_i2c_probe(struct i2c_client *client)
{
	struct fs15xx_dev *fsm;
	u16 dev_id = 0;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	fsm = devm_kzalloc(&client->dev, sizeof(*fsm), GFP_KERNEL);
	if (!fsm)
		return -ENOMEM;

	fsm->client = client;
	fsm->dev = &client->dev;
	mutex_init(&fsm->lock);
	i2c_set_clientdata(client, fsm);

	fsm->rst_gpio = of_get_named_gpio(client->dev.of_node, "fsm,rst-gpio", 0);
	fsm->irq_gpio = of_get_named_gpio(client->dev.of_node, "fsm,irq-gpio", 0);
	if (gpio_is_valid(fsm->rst_gpio)) {
		ret = devm_gpio_request_one(fsm->dev, fsm->rst_gpio,
					    GPIOF_OUT_INIT_HIGH, "fs15xx_rst");
		if (ret)
			dev_warn(fsm->dev, "request rst gpio failed: %d\n", ret);
		usleep_range(5000, 6000);
	}

	ret = fs15xx_reg_read(fsm, FS15XX_REG_DEV_ID, &dev_id);
	if (ret)
		return dev_err_probe(fsm->dev, ret,
				     "fs15xx@0x%02x read dev_id failed\n",
				     client->addr);
	fsm->dev_id = dev_id;
	dev_info(fsm->dev, "FS15xx detected at 0x%02x: dev_id=0x%04x\n",
		 client->addr, dev_id);

	fs15xx_reg_init(fsm);

	ret = sysfs_create_group(&fsm->dev->kobj, &fs15xx_attr_group);
	if (ret)
		dev_warn(fsm->dev, "sysfs_create_group failed: %d\n", ret);

	mutex_lock(&fs15xx_list_lock);
	list_add_tail(&fsm->list, &fs15xx_dev_list);
	mutex_unlock(&fs15xx_list_lock);

	return 0;
}

static void fs15xx_i2c_remove(struct i2c_client *client)
{
	struct fs15xx_dev *fsm = i2c_get_clientdata(client);

	if (!fsm)
		return;

	fs15xx_shut_down(fsm);
	sysfs_remove_group(&fsm->dev->kobj, &fs15xx_attr_group);

	mutex_lock(&fs15xx_list_lock);
	list_del(&fsm->list);
	mutex_unlock(&fs15xx_list_lock);
}

static const struct i2c_device_id fs15xx_i2c_id[] = {
	{ "fs15xx", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, fs15xx_i2c_id);

static const struct of_device_id fs15xx_of_match[] = {
	{ .compatible = "foursemi,fs15xx" },
	{ }
};
MODULE_DEVICE_TABLE(of, fs15xx_of_match);

static struct i2c_driver fs15xx_i2c_driver = {
	.probe = fs15xx_i2c_probe,
	.remove = fs15xx_i2c_remove,
	.id_table = fs15xx_i2c_id,
	.driver = {
		.name = "fs15xx",
		.of_match_table = fs15xx_of_match,
	},
};

module_i2c_driver(fs15xx_i2c_driver);

MODULE_AUTHOR("FourSemi SW <support@foursemi.com>");
MODULE_DESCRIPTION("FourSemi FS1599 Smart PA Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
