// SPDX-License-Identifier: GPL-2.0
/*
 * Transsion OTG Boost Control Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 */

#include <linux/kstrtox.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/pinctrl/consumer.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#include "charger_class.h"

struct tran_otg_info {
	struct device *dev;
	struct charger_device *primary_chg;
	struct pinctrl *pinctrl;
	struct pinctrl_state *pin_dcp_low;
	struct pinctrl_state *pin_dcp_high;
	struct mutex lock;
	bool otg_en;
	int debug_val;
};

static int tran_otg_enable_vbus(struct tran_otg_info *info, bool en)
{
	int ret = 0;

	mutex_lock(&info->lock);
	if (info->pinctrl) {
		if (en && info->pin_dcp_high)
			pinctrl_select_state(info->pinctrl, info->pin_dcp_high);
		else if (!en && info->pin_dcp_low)
			pinctrl_select_state(info->pinctrl, info->pin_dcp_low);
	}
	if (!info->primary_chg)
		info->primary_chg = get_charger_by_name("primary_chg");
	if (info->primary_chg) {
		charger_dev_kick_wdt(info->primary_chg);
		ret = charger_dev_enable_otg(info->primary_chg, en);
	}
	info->otg_en = en;
	mutex_unlock(&info->lock);
	return ret;
}

static ssize_t OTG_CTL_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct tran_otg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->otg_en);
}

static ssize_t OTG_CTL_store(struct device *dev,
			     struct device_attribute *attr,
			     const char *buf, size_t count)
{
	struct tran_otg_info *info = dev_get_drvdata(dev);
	bool en;
	int ret;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	ret = tran_otg_enable_vbus(info, en);
	return ret ? ret : count;
}
static DEVICE_ATTR_RW(OTG_CTL);

static ssize_t otg_debug_show(struct device *dev,
			      struct device_attribute *attr, char *buf)
{
	struct tran_otg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->debug_val);
}

static ssize_t otg_debug_store(struct device *dev,
			       struct device_attribute *attr,
			       const char *buf, size_t count)
{
	struct tran_otg_info *info = dev_get_drvdata(dev);

	if (kstrtoint(buf, 0, &info->debug_val))
		return -EINVAL;
	return count;
}
static DEVICE_ATTR_RW(otg_debug);

static struct attribute *tran_otg_attrs[] = {
	&dev_attr_OTG_CTL.attr,
	&dev_attr_otg_debug.attr,
	NULL,
};

static const struct attribute_group tran_otg_attr_group = {
	.attrs = tran_otg_attrs,
};

static int tran_otg_probe(struct platform_device *pdev)
{
	struct tran_otg_info *info;
	int ret;

	info = devm_kzalloc(&pdev->dev, sizeof(*info), GFP_KERNEL);
	if (!info)
		return -ENOMEM;

	info->dev = &pdev->dev;
	mutex_init(&info->lock);
	platform_set_drvdata(pdev, info);

	info->pinctrl = devm_pinctrl_get(&pdev->dev);
	if (!IS_ERR(info->pinctrl)) {
		info->pin_dcp_low = pinctrl_lookup_state(info->pinctrl, "otg_dcp_low");
		info->pin_dcp_high = pinctrl_lookup_state(info->pinctrl, "otg_dcp_high");
		if (IS_ERR(info->pin_dcp_low)) info->pin_dcp_low = NULL;
		if (IS_ERR(info->pin_dcp_high)) info->pin_dcp_high = NULL;
	} else {
		info->pinctrl = NULL;
	}

	ret = sysfs_create_group(&pdev->dev.kobj, &tran_otg_attr_group);
	if (ret)
		dev_warn(&pdev->dev, "sysfs_create_group failed: %d\n", ret);

	dev_info(&pdev->dev, "tran_otg probed\n");
	return 0;
}

static void tran_otg_remove(struct platform_device *pdev)
{
	struct tran_otg_info *info = platform_get_drvdata(pdev);

	if (info && info->otg_en)
		tran_otg_enable_vbus(info, false);
	sysfs_remove_group(&pdev->dev.kobj, &tran_otg_attr_group);
}

static const struct of_device_id tran_otg_of_match[] = {
	{ .compatible = "tran,otg_fun" },
	{ }
};
MODULE_DEVICE_TABLE(of, tran_otg_of_match);

static struct platform_driver tran_otg_driver = {
	.probe = tran_otg_probe,
	.remove = tran_otg_remove,
	.driver = {
		.name = "tran_otg",
		.of_match_table = tran_otg_of_match,
	},
};

module_platform_driver(tran_otg_driver);

MODULE_DESCRIPTION("Transsion OTG Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
