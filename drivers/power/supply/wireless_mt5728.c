// SPDX-License-Identifier: GPL-2.0
/*
 * Maxic MT5728 Wireless Power Receiver Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Matches dtbo_a fragment@40 mt5728@2b on i2c3:
 *   compatible = "mediatek,mt5728", reg = <0x2b>
 *   powergood-gpios = <&pio 21 0>, eint_wpc-gpios = <&pio 15 0>,
 *   wired-gpios = <&pio 5 0>
 *   vboost = 5300000 uV, iboost = 1200000 uA
 * Key registers RE'd from stock wireless_mt5728.ko:
 *   0x0000: Chip ID (16-bit LE)
 *   0x0006: Command (16-bit LE)
 *   0x002E: RX Vout set (mV, 16-bit LE)
 *   0x0073: Vout control status (8-bit)
 *   0x00D8: RX temperature (16-bit LE)
 */

#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/kstrtox.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/pinctrl/consumer.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/slab.h>

#include "charger_class.h"

#define MT5728_REG_CHIP_ID	0x0000
#define MT5728_REG_CMD		0x0006
#define MT5728_REG_VOUT_SET	0x002E
#define MT5728_REG_VOUT_CTRL	0x0073
#define MT5728_REG_RX_TEMP	0x00D8

#define MT5728_CMD_VOUT_CHANGE	BIT(0)

struct mt5728_chip {
	struct i2c_client *client;
	struct device *dev;
	struct regmap *regmap;
	struct power_supply *psy;
	struct power_supply_desc psy_desc;
	struct charger_device *primary_chg;
	struct mutex lock;

	struct pinctrl *pinctrl;
	struct pinctrl_state *pin_default;
	struct pinctrl_state *pin_rev_high;
	struct pinctrl_state *pin_rev_low;
	struct pinctrl_state *pin_sleep_high;
	struct pinctrl_state *pin_sleep_low;
	struct pinctrl_state *pin_wired_close;
	struct pinctrl_state *pin_wired_open;

	int pg_gpio;
	int eint_gpio;
	int wired_gpio;
	u32 vboost_uv;
	u32 iboost_ua;
	u16 chip_id;
	bool wls_online;
	bool reverse_en;
};

static const struct regmap_config mt5728_regmap_config = {
	.reg_bits = 16,
	.val_bits = 8,
	.max_register = 0x0FFF,
};

static int mt5728_read_u16(struct mt5728_chip *chip, u16 reg, u16 *val)
{
	u8 buf[2] = { 0 };
	int ret;

	ret = regmap_bulk_read(chip->regmap, reg, buf, 2);
	if (ret)
		return ret;
	*val = (u16)buf[0] | ((u16)buf[1] << 8);
	return 0;
}

static int mt5728_write_u16(struct mt5728_chip *chip, u16 reg, u16 val)
{
	u8 buf[2] = { (u8)(val & 0xFF), (u8)(val >> 8) };

	return regmap_bulk_write(chip->regmap, reg, buf, 2);
}

static int mt5728_get_pg_state(struct mt5728_chip *chip)
{
	struct gpio_desc *desc;

	if (!gpio_is_valid(chip->pg_gpio))
		return 0;
	desc = gpio_to_desc(chip->pg_gpio);
	/* Stock wireless_mt5728.ko mt5728_pg_int: GPIO low (0) = power on */
	return desc ? !gpiod_get_raw_value(desc) : 0;
}

static int mt5728_set_vout_mv(struct mt5728_chip *chip, u16 mv)
{
	int ret;

	mutex_lock(&chip->lock);
	ret = mt5728_write_u16(chip, MT5728_REG_VOUT_SET, mv);
	if (!ret)
		ret = mt5728_write_u16(chip, MT5728_REG_CMD, MT5728_CMD_VOUT_CHANGE);
	mutex_unlock(&chip->lock);
	return ret;
}

static int mt5728_set_reverse(struct mt5728_chip *chip, bool en)
{
	mutex_lock(&chip->lock);
	if (!chip->primary_chg)
		chip->primary_chg = get_charger_by_name("primary_chg");
	if (en) {
		if (chip->pinctrl && chip->pin_wired_close)
			pinctrl_select_state(chip->pinctrl, chip->pin_wired_close);
		if (chip->primary_chg) {
			charger_dev_set_boost_current_limit(chip->primary_chg,
							    chip->iboost_ua);
			charger_dev_enable_otg(chip->primary_chg, true);
		}
		msleep(50);
		if (chip->pinctrl && chip->pin_rev_high)
			pinctrl_select_state(chip->pinctrl, chip->pin_rev_high);
	} else {
		if (chip->primary_chg)
			charger_dev_enable_otg(chip->primary_chg, false);
		if (chip->pinctrl && chip->pin_rev_low)
			pinctrl_select_state(chip->pinctrl, chip->pin_rev_low);
		msleep(50);
		if (chip->pinctrl && chip->pin_wired_open)
			pinctrl_select_state(chip->pinctrl, chip->pin_wired_open);
	}
	chip->reverse_en = en;
	mutex_unlock(&chip->lock);
	if (chip->psy)
		power_supply_changed(chip->psy);
	return 0;
}

static enum power_supply_property mt5728_psy_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_VOLTAGE_MAX,
	POWER_SUPPLY_PROP_CURRENT_MAX,
	POWER_SUPPLY_PROP_MANUFACTURER,
};

static int mt5728_psy_get_prop(struct power_supply *psy,
			       enum power_supply_property psp,
			       union power_supply_propval *val)
{
	struct mt5728_chip *chip = power_supply_get_drvdata(psy);
	u16 raw = 0;

	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = mt5728_get_pg_state(chip) || chip->wls_online;
		break;
	case POWER_SUPPLY_PROP_TEMP:
		if (mt5728_read_u16(chip, MT5728_REG_RX_TEMP, &raw) == 0)
			val->intval = (int)(s16)raw;
		else
			val->intval = 250;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_MAX:
		val->intval = chip->vboost_uv;
		break;
	case POWER_SUPPLY_PROP_CURRENT_MAX:
		val->intval = chip->iboost_ua;
		break;
	case POWER_SUPPLY_PROP_MANUFACTURER:
		val->strval = "Maxic";
		break;
	default:
		return -EINVAL;
	}
	return 0;
}

static ssize_t chip_id_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct mt5728_chip *chip = dev_get_drvdata(dev);

	mt5728_read_u16(chip, MT5728_REG_CHIP_ID, &chip->chip_id);
	return sysfs_emit(buf, "0x%04x\n", chip->chip_id);
}
static DEVICE_ATTR_RO(chip_id);

static ssize_t rx_temp_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct mt5728_chip *chip = dev_get_drvdata(dev);
	u16 temp = 0;
	int ret = mt5728_read_u16(chip, MT5728_REG_RX_TEMP, &temp);

	if (ret)
		return ret;
	return sysfs_emit(buf, "%u\n", temp);
}
static DEVICE_ATTR_RO(rx_temp);

static ssize_t epp_set_vout_store(struct device *dev,
				  struct device_attribute *attr,
				  const char *buf, size_t count)
{
	struct mt5728_chip *chip = dev_get_drvdata(dev);
	u16 mv;
	int ret;

	if (kstrtou16(buf, 0, &mv))
		return -EINVAL;
	ret = mt5728_set_vout_mv(chip, mv);
	return ret ? ret : count;
}
static DEVICE_ATTR_WO(epp_set_vout);

static ssize_t reverse_en_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct mt5728_chip *chip = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", chip->reverse_en);
}

static ssize_t reverse_en_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct mt5728_chip *chip = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	mt5728_set_reverse(chip, en);
	return count;
}
static DEVICE_ATTR_RW(reverse_en);

static struct attribute *mt5728_attrs[] = {
	&dev_attr_chip_id.attr,
	&dev_attr_rx_temp.attr,
	&dev_attr_epp_set_vout.attr,
	&dev_attr_reverse_en.attr,
	NULL,
};

static const struct attribute_group mt5728_attr_group = {
	.attrs = mt5728_attrs,
};

static irqreturn_t mt5728_irq_handler(int irq, void *data)
{
	struct mt5728_chip *chip = data;

	chip->wls_online = !!mt5728_get_pg_state(chip);
	if (chip->psy)
		power_supply_changed(chip->psy);
	return IRQ_HANDLED;
}

static void mt5728_init_pinctrl(struct mt5728_chip *chip)
{
	chip->pinctrl = devm_pinctrl_get(chip->dev);
	if (IS_ERR(chip->pinctrl)) {
		dev_info(chip->dev, "no mt5728 pinctrl (%ld)\n", PTR_ERR(chip->pinctrl));
		chip->pinctrl = NULL;
		return;
	}
	chip->pin_default = pinctrl_lookup_state(chip->pinctrl, "default");
	chip->pin_rev_high = pinctrl_lookup_state(chip->pinctrl, "reverse_high");
	chip->pin_rev_low = pinctrl_lookup_state(chip->pinctrl, "reverse_low");
	chip->pin_sleep_high = pinctrl_lookup_state(chip->pinctrl, "sleep_high");
	chip->pin_sleep_low = pinctrl_lookup_state(chip->pinctrl, "sleep_low");
	chip->pin_wired_close = pinctrl_lookup_state(chip->pinctrl, "wired_close");
	chip->pin_wired_open = pinctrl_lookup_state(chip->pinctrl, "wired_open");
	if (IS_ERR(chip->pin_rev_high)) chip->pin_rev_high = NULL;
	if (IS_ERR(chip->pin_rev_low)) chip->pin_rev_low = NULL;
	if (IS_ERR(chip->pin_sleep_high)) chip->pin_sleep_high = NULL;
	if (IS_ERR(chip->pin_sleep_low)) chip->pin_sleep_low = NULL;
	if (IS_ERR(chip->pin_wired_close)) chip->pin_wired_close = NULL;
	if (IS_ERR(chip->pin_wired_open)) chip->pin_wired_open = NULL;
	/* Ensure wired charging path is open and reverse/sleep states are idle */
	if (chip->pin_rev_low)
		pinctrl_select_state(chip->pinctrl, chip->pin_rev_low);
	if (chip->pin_sleep_low)
		pinctrl_select_state(chip->pinctrl, chip->pin_sleep_low);
	if (chip->pin_wired_open)
		pinctrl_select_state(chip->pinctrl, chip->pin_wired_open);
}

static int mt5728_probe(struct i2c_client *client)
{
	struct mt5728_chip *chip;
	struct device_node *np = client->dev.of_node;
	struct power_supply_config psy_cfg = {};
	int irq, ret;

	chip = devm_kzalloc(&client->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	chip->client = client;
	chip->dev = &client->dev;
	chip->vboost_uv = 5300000;
	chip->iboost_ua = 1200000;
	mutex_init(&chip->lock);
	i2c_set_clientdata(client, chip);

	chip->regmap = devm_regmap_init_i2c(client, &mt5728_regmap_config);
	if (IS_ERR(chip->regmap))
		return dev_err_probe(chip->dev, PTR_ERR(chip->regmap),
				     "regmap init failed\n");

	if (np) {
		chip->pg_gpio = of_get_named_gpio(np, "powergood-gpios", 0);
		chip->eint_gpio = of_get_named_gpio(np, "eint_wpc-gpios", 0);
		chip->wired_gpio = of_get_named_gpio(np, "wired-gpios", 0);
		of_property_read_u32(np, "vboost", &chip->vboost_uv);
		of_property_read_u32(np, "iboost", &chip->iboost_ua);
	} else {
		chip->pg_gpio = -1;
		chip->eint_gpio = -1;
		chip->wired_gpio = -1;
	}

	if (gpio_is_valid(chip->pg_gpio))
		devm_gpio_request_one(chip->dev, chip->pg_gpio, GPIOF_IN, "mt5728_pg");
	if (gpio_is_valid(chip->wired_gpio))
		devm_gpio_request_one(chip->dev, chip->wired_gpio, GPIOF_IN, "mt5728_wired");
	if (gpio_is_valid(chip->eint_gpio)) {
		devm_gpio_request_one(chip->dev, chip->eint_gpio, GPIOF_IN, "mt5728_eint");
		irq = gpiod_to_irq(gpio_to_desc(chip->eint_gpio));
		if (irq > 0) {
			ret = devm_request_threaded_irq(chip->dev, irq, NULL,
							mt5728_irq_handler,
							IRQF_TRIGGER_RISING |
							IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
							"mt5728_wpc", chip);
			if (ret)
				dev_warn(chip->dev, "request irq %d failed: %d\n", irq, ret);
		}
	}

	mt5728_init_pinctrl(chip);
	chip->wls_online = !!mt5728_get_pg_state(chip);

	chip->psy_desc.name = "wireless";
	chip->psy_desc.type = POWER_SUPPLY_TYPE_WIRELESS;
	chip->psy_desc.properties = mt5728_psy_props;
	chip->psy_desc.num_properties = ARRAY_SIZE(mt5728_psy_props);
	chip->psy_desc.get_property = mt5728_psy_get_prop;

	psy_cfg.drv_data = chip;
	psy_cfg.fwnode = of_fwnode_handle(np);
	chip->psy = devm_power_supply_register(chip->dev, &chip->psy_desc, &psy_cfg);
	if (IS_ERR(chip->psy)) {
		dev_warn(chip->dev, "register wireless psy failed: %ld\n",
			 PTR_ERR(chip->psy));
		chip->psy = NULL;
	}

	ret = sysfs_create_group(&chip->dev->kobj, &mt5728_attr_group);
	if (ret)
		dev_warn(chip->dev, "sysfs_create_group failed: %d\n", ret);

	/* Note: MT5728 only ACKs I2C while powered on pad or in TX mode */
	if (mt5728_read_u16(chip, MT5728_REG_CHIP_ID, &chip->chip_id) == 0)
		dev_info(chip->dev, "MT5728 wireless RX ready (chip_id=0x%04x)\n",
			 chip->chip_id);
	else
		dev_info(chip->dev, "MT5728 registered (standby, awaiting pad/TX power)\n");

	return 0;
}

static void mt5728_remove(struct i2c_client *client)
{
	struct mt5728_chip *chip = i2c_get_clientdata(client);

	if (chip)
		sysfs_remove_group(&chip->dev->kobj, &mt5728_attr_group);
}

static const struct i2c_device_id mt5728_i2c_id[] = {
	{ "mt5728", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, mt5728_i2c_id);

static const struct of_device_id mt5728_of_match[] = {
	{ .compatible = "mediatek,mt5728" },
	{ }
};
MODULE_DEVICE_TABLE(of, mt5728_of_match);

static struct i2c_driver mt5728_driver = {
	.probe = mt5728_probe,
	.remove = mt5728_remove,
	.id_table = mt5728_i2c_id,
	.driver = {
		.name = "mt5728",
		.of_match_table = mt5728_of_match,
	},
};

module_i2c_driver(mt5728_driver);

MODULE_DESCRIPTION("MT5728 Wireless Power Receiver (X678B 6.12)");
MODULE_LICENSE("GPL");
