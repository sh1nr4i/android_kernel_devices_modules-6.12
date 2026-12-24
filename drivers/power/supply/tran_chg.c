// SPDX-License-Identifier: GPL-2.0
/*
 * Transsion Charging Policy / Thermal / JEITA Helper Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 */

#include <linux/kstrtox.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/slab.h>

#include "charger_class.h"
#include "tran_common_class.h"

struct tran_chg_info {
	struct device *dev;
	struct charger_device *primary_chg;
	struct mutex lock;
	bool support_otg_dcp;
	bool enable_pcb_tml;
	u32 pcb_temp_step_one;
	int cam_state;
	int call_state;
	int pcb_thermal;
	int bat_temp_override;
	u32 limit_ua;
};

static ssize_t tran_cam_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->cam_state);
}

static ssize_t tran_cam_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	if (kstrtoint(buf, 0, &info->cam_state))
		return -EINVAL;
	return count;
}
static DEVICE_ATTR_RW(tran_cam);

static ssize_t tran_call_state_show(struct device *dev,
				    struct device_attribute *attr, char *buf)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->call_state);
}

static ssize_t tran_call_state_store(struct device *dev,
				     struct device_attribute *attr,
				     const char *buf, size_t count)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	if (kstrtoint(buf, 0, &info->call_state))
		return -EINVAL;
	return count;
}
static DEVICE_ATTR_RW(tran_call_state);

static ssize_t tran_pcb_thermal_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->pcb_thermal);
}

static ssize_t tran_pcb_thermal_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	if (kstrtoint(buf, 0, &info->pcb_thermal))
		return -EINVAL;
	return count;
}
static DEVICE_ATTR_RW(tran_pcb_thermal);

static ssize_t tran_set_current_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", info->limit_ua);
}

static ssize_t tran_set_current_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);
	u32 uA;

	if (kstrtou32(buf, 0, &uA))
		return -EINVAL;

	mutex_lock(&info->lock);
	info->limit_ua = uA;
	if (!info->primary_chg)
		info->primary_chg = get_charger_by_name("primary_chg");
	if (info->primary_chg)
		charger_dev_set_charging_current(info->primary_chg, uA);
	mutex_unlock(&info->lock);
	return count;
}
static DEVICE_ATTR_RW(tran_set_current);

static ssize_t tran_bat_temp_show(struct device *dev,
				  struct device_attribute *attr, char *buf)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", info->bat_temp_override);
}

static ssize_t tran_bat_temp_store(struct device *dev,
				   struct device_attribute *attr,
				   const char *buf, size_t count)
{
	struct tran_chg_info *info = dev_get_drvdata(dev);

	if (kstrtoint(buf, 0, &info->bat_temp_override))
		return -EINVAL;
	return count;
}
static DEVICE_ATTR_RW(tran_bat_temp);

static struct attribute *tran_chg_attrs[] = {
	&dev_attr_tran_cam.attr,
	&dev_attr_tran_call_state.attr,
	&dev_attr_tran_pcb_thermal.attr,
	&dev_attr_tran_set_current.attr,
	&dev_attr_tran_bat_temp.attr,
	NULL,
};

static const struct attribute_group tran_chg_attr_group = {
	.attrs = tran_chg_attrs,
};

static int tran_battery_probe(struct platform_device *pdev)
{
	struct tran_chg_info *info;
	struct device_node *np = pdev->dev.of_node;
	int ret;

	info = devm_kzalloc(&pdev->dev, sizeof(*info), GFP_KERNEL);
	if (!info)
		return -ENOMEM;

	info->dev = &pdev->dev;
	mutex_init(&info->lock);
	platform_set_drvdata(pdev, info);

	if (np) {
		info->support_otg_dcp = of_property_read_bool(np, "support_otg_dcp");
		info->enable_pcb_tml = of_property_read_bool(np, "enable_pcb_tml");
		of_property_read_u32(np, "pcb_temp_step_one", &info->pcb_temp_step_one);
	}

	ret = sysfs_create_group(&pdev->dev.kobj, &tran_chg_attr_group);
	if (ret)
		dev_warn(&pdev->dev, "sysfs_create_group failed: %d\n", ret);

	dev_info(&pdev->dev, "tran_chg probed (otg_dcp=%d pcb_tml=%d step1=%u)\n",
		 info->support_otg_dcp, info->enable_pcb_tml,
		 info->pcb_temp_step_one);
	return 0;
}

static void tran_battery_remove(struct platform_device *pdev)
{
	sysfs_remove_group(&pdev->dev.kobj, &tran_chg_attr_group);
}

static const struct of_device_id tran_chg_of_match[] = {
	{ .compatible = "tran,chg_fun" },
	{ }
};
MODULE_DEVICE_TABLE(of, tran_chg_of_match);

static struct platform_driver tran_chg_driver = {
	.probe = tran_battery_probe,
	.remove = tran_battery_remove,
	.driver = {
		.name = "tran_chg",
		.of_match_table = tran_chg_of_match,
	},
};

module_platform_driver(tran_chg_driver);

MODULE_DESCRIPTION("Transsion Charging Control Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
