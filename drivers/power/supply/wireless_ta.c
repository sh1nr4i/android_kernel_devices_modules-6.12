// SPDX-License-Identifier: GPL-2.0
/*
 * Transsion Wireless Fast Charge TA Adapter Class Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 */

#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/slab.h>

#include "adapter_class.h"

struct wireless_ta_info {
	struct device *dev;
	struct adapter_device *adapter_dev;
	struct adapter_properties props;
	int target_mv;
	int target_ma;
	u32 wdt_ms;
	bool wdt_en;
};

static int wireless_get_status(struct adapter_device *dev,
			       struct adapter_status *sta)
{
	struct power_supply *psy = power_supply_get_by_name("wireless");
	union power_supply_propval val = { 0 };

	memset(sta, 0, sizeof(*sta));
	sta->temperature = 25;
	if (psy) {
		if (power_supply_get_property(psy, POWER_SUPPLY_PROP_TEMP, &val) == 0)
			sta->temperature = val.intval / 10;
		power_supply_put(psy);
	}
	return MTK_ADAPTER_OK;
}

static int wireless_set_cap(struct adapter_device *dev,
			    enum adapter_cap_type type, int mV, int mA)
{
	struct wireless_ta_info *info = adapter_dev_get_drvdata(dev);

	info->target_mv = mV;
	info->target_ma = mA;
	return MTK_ADAPTER_OK;
}

static int wireless_get_output(struct adapter_device *dev, int *mV, int *mA)
{
	struct wireless_ta_info *info = adapter_dev_get_drvdata(dev);

	*mV = info->target_mv ? info->target_mv : 5000;
	*mA = info->target_ma ? info->target_ma : 1000;
	return MTK_ADAPTER_OK;
}

static int wireless_is_cc(struct adapter_device *dev, bool *cc)
{
	*cc = false;
	return MTK_ADAPTER_OK;
}

static int wireless_set_wdt(struct adapter_device *dev, u32 ms)
{
	struct wireless_ta_info *info = adapter_dev_get_drvdata(dev);

	info->wdt_ms = ms;
	return MTK_ADAPTER_OK;
}

static int wireless_enable_wdt(struct adapter_device *dev, bool en)
{
	struct wireless_ta_info *info = adapter_dev_get_drvdata(dev);

	info->wdt_en = en;
	return MTK_ADAPTER_OK;
}

static int wireless_sync_volt(struct adapter_device *dev, u32 mV)
{
	struct wireless_ta_info *info = adapter_dev_get_drvdata(dev);

	info->target_mv = mV;
	return MTK_ADAPTER_OK;
}

static int wireless_send_hardreset(struct adapter_device *dev)
{
	return MTK_ADAPTER_OK;
}

static const struct adapter_ops wireless_ta_ops = {
	.get_status = wireless_get_status,
	.set_cap = wireless_set_cap,
	.get_output = wireless_get_output,
	.is_cc = wireless_is_cc,
	.set_wdt = wireless_set_wdt,
	.enable_wdt = wireless_enable_wdt,
	.sync_volt = wireless_sync_volt,
	.send_hardreset = wireless_send_hardreset,
};

static int wireless_ta_probe(struct platform_device *pdev)
{
	struct wireless_ta_info *info;

	info = devm_kzalloc(&pdev->dev, sizeof(*info), GFP_KERNEL);
	if (!info)
		return -ENOMEM;

	info->dev = &pdev->dev;
	info->props.alias_name = "wireless_ta";
	platform_set_drvdata(pdev, info);

	info->adapter_dev = adapter_device_register("wireless_ta", &pdev->dev,
						    info, &wireless_ta_ops,
						    &info->props);
	if (IS_ERR_OR_NULL(info->adapter_dev)) {
		int ret = IS_ERR(info->adapter_dev) ?
			  PTR_ERR(info->adapter_dev) : -ENODEV;
		return dev_err_probe(&pdev->dev, ret,
				     "failed to register wireless_ta adapter\n");
	}

	dev_info(&pdev->dev, "wireless_ta adapter registered\n");
	return 0;
}

static void wireless_ta_remove(struct platform_device *pdev)
{
	struct wireless_ta_info *info = platform_get_drvdata(pdev);

	if (info && info->adapter_dev)
		adapter_device_unregister(info->adapter_dev);
}

static const struct of_device_id wireless_ta_of_match[] = {
	{ .compatible = "wireless_ta" },
	{ }
};
MODULE_DEVICE_TABLE(of, wireless_ta_of_match);

static struct platform_driver wireless_ta_driver = {
	.probe = wireless_ta_probe,
	.remove = wireless_ta_remove,
	.driver = {
		.name = "wireless_ta",
		.of_match_table = wireless_ta_of_match,
	},
};

module_platform_driver(wireless_ta_driver);

MODULE_DESCRIPTION("Transsion Wireless Fast Charge TA Adapter (X678B 6.12)");
MODULE_LICENSE("GPL");
