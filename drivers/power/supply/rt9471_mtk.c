// SPDX-License-Identifier: GPL-2.0
/*
 * Richtek RT9470/RT9471 Switching Charger Driver (MTK charger_class) for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Register map, fields, and linear ranges match upstream
 * kernel-6.12/drivers/power/supply/rt9471.c and X678B dtbo_a node rt-swchg@53.
 */

#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/linear_range.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/phy/phy.h>
#include <linux/power_supply.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/machine.h>
#include <linux/regulator/of_regulator.h>
#include <linux/slab.h>
#include <linux/workqueue.h>

#include "charger_class.h"

extern bool mtk_musb_is_host_configured(void);

#define RT9471_BC12_MAX_SDP_RETRIES	3
static const unsigned int rt9471_sdp_retry_ms[RT9471_BC12_MAX_SDP_RETRIES] = {
	2000, 3000, 5000
};

#define RT9471_REG_OTGCFG	0x00
#define RT9471_REG_TOP		0x01
#define RT9471_REG_FUNC		0x02
#define RT9471_REG_IBUS		0x03
#define RT9471_REG_VBUS		0x04
#define RT9471_REG_PRECHG	0x05
#define RT9471_REG_VCHG		0x07
#define RT9471_REG_ICHG		0x08
#define RT9471_REG_CHGTMR	0x09
#define RT9471_REG_EOC		0x0A
#define RT9471_REG_INFO		0x0B
#define RT9471_REG_JEITA	0x0C
#define RT9471_REG_PUMP_EXP	0x0D
#define RT9471_REG_DPDMDET	0x0E
#define RT9471_REG_ICSTAT	0x0F
#define RT9471_REG_STAT0	0x10
#define RT9471_REG_STAT1	0x11
#define RT9471_REG_STAT2	0x12
#define RT9471_REG_IRQ0		0x20
#define RT9471_REG_MASK0	0x30

#define RT9471_OTGCV_MASK	GENMASK(7, 6)
#define RT9471_OTGCC_MASK	BIT(0)
#define RT9471_OTGEN_MASK	BIT(1)
#define RT9471_SAFETMR_EN_MASK	BIT(7)
#define RT9471_SAFETMR_MASK	GENMASK(5, 4)
#define RT9471_VACOVP_MASK	GENMASK(7, 6)
#define RT9471_QON_RST_EN_MASK	BIT(3)
#define RT9471_NUM_IRQ_REGS	4

#define RT9471_OTGCV_MINUV	4850000
#define RT9471_OTGCV_STEPUV	150000
#define RT9471_NUM_VOTG		4

/* Device IDs */
#define RT9470_DEVID		0x09
#define RT9470D_DEVID		0x0A
#define RT9471_DEVID		0x0D
#define RT9471D_DEVID		0x0E

#define PHY_MODE_BC11_SET	1
#define PHY_MODE_BC11_CLR	2

enum rt9471_fields {
	F_WDT = 0,
	F_WDT_RST,
	F_CHG_EN,
	F_HZ,
	F_BATFET_DIS,
	F_AICR,
	F_AICC_EN,
	F_MIVR,
	F_IPRE_CHG,
	F_VPRE_CHG,
	F_VBAT_REG,
	F_ICHG_REG,
	F_EOC_RST,
	F_TE,
	F_IEOC_CHG,
	F_DEVICE_ID,
	F_REG_RST,
	F_BC12_EN,
	F_IC_STAT,
	F_PORT_STAT,
	F_ST_CHG_DONE,
	F_ST_CHG_RDY,
	F_ST_VBUS_GD,
	F_MAX_FIELDS
};

enum rt9471_ranges {
	RT9471_RANGE_AICR = 0,
	RT9471_RANGE_MIVR,
	RT9471_RANGE_IPRE,
	RT9471_RANGE_VCHG,
	RT9471_RANGE_ICHG,
	RT9471_RANGE_IEOC,
	RT9471_MAX_RANGES
};

enum {
	RT9471_PORTSTAT_APPLE_10W = 8,
	RT9471_PORTSTAT_SAMSUNG_10W,
	RT9471_PORTSTAT_APPLE_5W,
	RT9471_PORTSTAT_APPLE_12W,
	RT9471_PORTSTAT_NSTD,
	RT9471_PORTSTAT_SDP,
	RT9471_PORTSTAT_CDP,
	RT9471_PORTSTAT_DCP,
};

enum {
	RT9471_ICSTAT_SLEEP = 0,
	RT9471_ICSTAT_VBUSRDY,
	RT9471_ICSTAT_TRICKLECHG,
	RT9471_ICSTAT_PRECHG,
	RT9471_ICSTAT_FASTCHG,
	RT9471_ICSTAT_IEOC,
	RT9471_ICSTAT_BGCHG,
	RT9471_ICSTAT_CHGDONE,
	RT9471_ICSTAT_CHGFAULT,
	RT9471_ICSTAT_OTG = 15,
};

struct rt9471_desc {
	const char *chg_name;
	const char *chg_alias_name;
	u32 vac_ovp;
	u32 mivr;
	u32 aicr;
	u32 cv;
	u32 ichg;
	u32 ieoc;
	u32 safe_tmr;
	u32 wdt;
	bool en_safe_tmr;
	bool en_te;
	bool en_qon_rst;
};

struct rt9471_chip {
	struct device *dev;
	struct i2c_client *client;
	struct regmap *regmap;
	struct regmap_field *rm_fields[F_MAX_FIELDS];
	struct charger_device *chg_dev;
	struct charger_properties chg_props;
	struct regulator_dev *otg_rdev;
	struct power_supply *psy;
	struct power_supply_desc psy_desc;
	struct phy *usb_phy;
	struct rt9471_desc desc;
	struct mutex lock;
	struct delayed_work bc12_work;
	struct delayed_work sdp_retry_work;
	enum power_supply_type psy_type;
	enum power_supply_usb_type psy_usb_type;
	u8 dev_id;
	int hvdcp20_dp_gpio;
	int tc30_dm_gpio;
	int bc12_retry_cnt;
	bool bc12_en;
	bool online;
	bool otg_en;
};

static const struct reg_field rt9471_reg_fields[F_MAX_FIELDS] = {
	[F_WDT]		= REG_FIELD(RT9471_REG_TOP, 0, 1),
	[F_WDT_RST]	= REG_FIELD(RT9471_REG_TOP, 2, 2),
	[F_CHG_EN]	= REG_FIELD(RT9471_REG_FUNC, 0, 0),
	[F_HZ]		= REG_FIELD(RT9471_REG_FUNC, 5, 5),
	[F_BATFET_DIS]	= REG_FIELD(RT9471_REG_FUNC, 7, 7),
	[F_AICR]	= REG_FIELD(RT9471_REG_IBUS, 0, 5),
	[F_AICC_EN]	= REG_FIELD(RT9471_REG_IBUS, 7, 7),
	[F_MIVR]	= REG_FIELD(RT9471_REG_VBUS, 0, 3),
	[F_IPRE_CHG]	= REG_FIELD(RT9471_REG_PRECHG, 0, 3),
	[F_VPRE_CHG]	= REG_FIELD(RT9471_REG_PRECHG, 4, 6),
	[F_VBAT_REG]	= REG_FIELD(RT9471_REG_VCHG, 0, 6),
	[F_ICHG_REG]	= REG_FIELD(RT9471_REG_ICHG, 0, 5),
	[F_EOC_RST]	= REG_FIELD(RT9471_REG_EOC, 0, 0),
	[F_TE]		= REG_FIELD(RT9471_REG_EOC, 1, 1),
	[F_IEOC_CHG]	= REG_FIELD(RT9471_REG_EOC, 4, 7),
	[F_DEVICE_ID]	= REG_FIELD(RT9471_REG_INFO, 3, 6),
	[F_REG_RST]	= REG_FIELD(RT9471_REG_INFO, 7, 7),
	[F_BC12_EN]	= REG_FIELD(RT9471_REG_DPDMDET, 7, 7),
	[F_IC_STAT]	= REG_FIELD(RT9471_REG_ICSTAT, 0, 3),
	[F_PORT_STAT]	= REG_FIELD(RT9471_REG_ICSTAT, 4, 7),
	[F_ST_CHG_DONE]	= REG_FIELD(RT9471_REG_STAT0, 3, 3),
	[F_ST_CHG_RDY]	= REG_FIELD(RT9471_REG_STAT0, 6, 6),
	[F_ST_VBUS_GD]	= REG_FIELD(RT9471_REG_STAT0, 7, 7),
};

static const struct linear_range rt9471_chg_ranges[RT9471_MAX_RANGES] = {
	[RT9471_RANGE_AICR] = { .min = 50000,	.min_sel = 1, .max_sel = 63, .step = 50000 },
	[RT9471_RANGE_MIVR] = { .min = 3900000,	.min_sel = 0, .max_sel = 15, .step = 100000 },
	[RT9471_RANGE_IPRE] = { .min = 50000,	.min_sel = 0, .max_sel = 15, .step = 50000 },
	[RT9471_RANGE_VCHG] = { .min = 3900000,	.min_sel = 0, .max_sel = 80, .step = 10000 },
	[RT9471_RANGE_ICHG] = { .min = 0,	.min_sel = 0, .max_sel = 63, .step = 50000 },
	[RT9471_RANGE_IEOC] = { .min = 50000,	.min_sel = 0, .max_sel = 15, .step = 50000 },
};

static const struct regmap_config rt9471_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = 0x33,
};

static int rt9471_set_field_range(struct rt9471_chip *chip,
				  enum rt9471_fields field,
				  enum rt9471_ranges range, u32 val)
{
	unsigned int sel;

	linear_range_get_selector_within(&rt9471_chg_ranges[range], val, &sel);
	return regmap_field_write(chip->rm_fields[field], sel);
}

static int rt9471_get_field_range(struct rt9471_chip *chip,
				  enum rt9471_fields field,
				  enum rt9471_ranges range, u32 *val)
{
	unsigned int sel, rval;
	int ret;

	ret = regmap_field_read(chip->rm_fields[field], &sel);
	if (ret)
		return ret;
	ret = linear_range_get_value(&rt9471_chg_ranges[range], sel, &rval);
	if (ret)
		return ret;
	*val = rval;
	return 0;
}

static int rt9471_set_wdt(struct rt9471_chip *chip, u32 sec)
{
	unsigned int sel;

	if (sec == 0)
		sel = 0;
	else if (sec <= 40)
		sel = 1;
	else if (sec <= 80)
		sel = 2;
	else
		sel = 3;
	return regmap_field_write(chip->rm_fields[F_WDT], sel);
}

static int rt9471_set_vac_ovp_val(struct rt9471_chip *chip, u32 uV)
{
	unsigned int val;

	if (uV <= 6500000)
		val = 0;
	else if (uV <= 10500000)
		val = 1;
	else if (uV <= 14000000)
		val = 2;
	else
		val = 3;

	return regmap_update_bits(chip->regmap, RT9471_REG_VBUS,
				  RT9471_VACOVP_MASK, val << 6);
}

static int rt9471_set_safe_tmr(struct rt9471_chip *chip, u32 hr, bool en)
{
	unsigned int sel;

	if (hr <= 5)
		sel = 0;
	else if (hr <= 10)
		sel = 1;
	else if (hr <= 15)
		sel = 2;
	else
		sel = 3;

	return regmap_update_bits(chip->regmap, RT9471_REG_CHGTMR,
				  RT9471_SAFETMR_EN_MASK | RT9471_SAFETMR_MASK,
				  (en ? RT9471_SAFETMR_EN_MASK : 0) | (sel << 4));
}

/* ---------------- MTK charger_ops ---------------- */

static int rt9471_plug_in(struct charger_device *chg_dev)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_wdt(chip, chip->desc.wdt);
}

static bool rt9471_vbus_online(struct rt9471_chip *chip);
static int rt9471_read_pmic_vbus_mv(void);
static void rt9471_reset_port_state_locked(struct rt9471_chip *chip);

static int rt9471_plug_out(struct charger_device *chg_dev)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int vbus_mv;
	bool changed = false;

	regmap_field_write(chip->rm_fields[F_HZ], 0);
	/*
	 * While F_HZ was 1 during PE5.0/RFC, rt9471_vbus_online() kept
	 * reporting online=true so detach IRQs and ONLINE=0 were ignored.
	 * Now that F_HZ=0, re-check VBUS_GD and real pmic_vbus ADC and reset
	 * stale port state on real unplug so the next replug always starts
	 * BC1.2 cleanly and online never deadlocks at 1 when unplugged.
	 */
	vbus_mv = rt9471_read_pmic_vbus_mv();
	mutex_lock(&chip->lock);
	if (!rt9471_vbus_online(chip) || (vbus_mv >= 0 && vbus_mv < 2500)) {
		cancel_delayed_work(&chip->bc12_work);
		cancel_delayed_work(&chip->sdp_retry_work);
		if (chip->online || chip->bc12_en ||
		    chip->psy_usb_type != POWER_SUPPLY_USB_TYPE_UNKNOWN)
			changed = true;
		rt9471_reset_port_state_locked(chip);
	}
	mutex_unlock(&chip->lock);
	if (changed && chip->psy)
		power_supply_changed(chip->psy);
	return rt9471_set_wdt(chip, 0);
}

static int rt9471_enable(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return regmap_field_write(chip->rm_fields[F_CHG_EN], en ? 1 : 0);
}

static int rt9471_is_enabled(struct charger_device *chg_dev, bool *en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_field_read(chip->rm_fields[F_CHG_EN], &val);
	if (!ret)
		*en = !!val;
	return ret;
}

static void rt9471_rearm_sdp_retry_if_needed(struct rt9471_chip *chip)
{
	mutex_lock(&chip->lock);
	if (chip->online && !chip->bc12_en &&
	    (chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_UNKNOWN ||
	     chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_SDP) &&
	    chip->bc12_retry_cnt < RT9471_BC12_MAX_SDP_RETRIES &&
	    !mtk_musb_is_host_configured())
		mod_delayed_work(system_wq, &chip->sdp_retry_work,
				 msecs_to_jiffies(1000));
	mutex_unlock(&chip->lock);
}

static void rt9471_on_hz_cleared(struct rt9471_chip *chip)
{
	bool changed = false;

	mutex_lock(&chip->lock);
	if (!rt9471_vbus_online(chip)) {
		cancel_delayed_work(&chip->bc12_work);
		cancel_delayed_work(&chip->sdp_retry_work);
		if (chip->online || chip->bc12_en ||
		    chip->psy_usb_type != POWER_SUPPLY_USB_TYPE_UNKNOWN)
			changed = true;
		rt9471_reset_port_state_locked(chip);
		mutex_unlock(&chip->lock);
		if (changed && chip->psy)
			power_supply_changed(chip->psy);
		return;
	}
	mutex_unlock(&chip->lock);
	rt9471_rearm_sdp_retry_if_needed(chip);
}

static int rt9471_enable_chip(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret;

	ret = regmap_field_write(chip->rm_fields[F_HZ], en ? 0 : 1);
	if (!ret && en)
		rt9471_on_hz_cleared(chip);
	return ret;
}

static int rt9471_is_chip_enabled(struct charger_device *chg_dev, bool *en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_field_read(chip->rm_fields[F_HZ], &val);
	if (!ret)
		*en = !val;
	return ret;
}

static int rt9471_get_ichg(struct charger_device *chg_dev, u32 *uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_get_field_range(chip, F_ICHG_REG, RT9471_RANGE_ICHG, uA);
}

static int rt9471_set_ichg(struct charger_device *chg_dev, u32 uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_field_range(chip, F_ICHG_REG, RT9471_RANGE_ICHG, uA);
}

static int rt9471_get_min_ichg(struct charger_device *chg_dev, u32 *uA)
{
	*uA = 50000;
	return 0;
}

static int rt9471_set_cv(struct charger_device *chg_dev, u32 uV)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_field_range(chip, F_VBAT_REG, RT9471_RANGE_VCHG, uV);
}

static int rt9471_get_cv(struct charger_device *chg_dev, u32 *uV)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_get_field_range(chip, F_VBAT_REG, RT9471_RANGE_VCHG, uV);
}

static int rt9471_get_aicr(struct charger_device *chg_dev, u32 *uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_get_field_range(chip, F_AICR, RT9471_RANGE_AICR, uA);
}

static int rt9471_set_aicr(struct charger_device *chg_dev, u32 uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_field_range(chip, F_AICR, RT9471_RANGE_AICR, uA);
}

static int rt9471_get_min_aicr(struct charger_device *chg_dev, u32 *uA)
{
	*uA = 50000;
	return 0;
}

static int rt9471_get_ieoc(struct charger_device *chg_dev, u32 *uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_get_field_range(chip, F_IEOC_CHG, RT9471_RANGE_IEOC, uA);
}

static int rt9471_set_ieoc(struct charger_device *chg_dev, u32 uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_field_range(chip, F_IEOC_CHG, RT9471_RANGE_IEOC, uA);
}

static int rt9471_kick_wdt(struct charger_device *chg_dev)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return regmap_field_write(chip->rm_fields[F_WDT_RST], 1);
}

static int rt9471_set_mivr(struct charger_device *chg_dev, u32 uV)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_field_range(chip, F_MIVR, RT9471_RANGE_MIVR, uV);
}

static int rt9471_get_mivr(struct charger_device *chg_dev, u32 *uV)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_get_field_range(chip, F_MIVR, RT9471_RANGE_MIVR, uV);
}

static int rt9471_get_mivr_state(struct charger_device *chg_dev, bool *in_loop)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_read(chip->regmap, RT9471_REG_STAT1, &val);
	if (!ret)
		*in_loop = !!(val & BIT(7));
	return ret;
}

static int rt9471_enable_powerpath(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret;

	ret = regmap_field_write(chip->rm_fields[F_HZ], en ? 0 : 1);
	if (!ret && en)
		rt9471_on_hz_cleared(chip);
	return ret;
}

static int rt9471_is_powerpath_enabled(struct charger_device *chg_dev, bool *en)
{
	return rt9471_is_chip_enabled(chg_dev, en);
}

static int rt9471_enable_safety_timer(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return regmap_update_bits(chip->regmap, RT9471_REG_CHGTMR,
				  RT9471_SAFETMR_EN_MASK,
				  en ? RT9471_SAFETMR_EN_MASK : 0);
}

static int rt9471_is_safety_timer_enabled(struct charger_device *chg_dev, bool *en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_read(chip->regmap, RT9471_REG_CHGTMR, &val);
	if (!ret)
		*en = !!(val & RT9471_SAFETMR_EN_MASK);
	return ret;
}

static int rt9471_enable_te(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return regmap_field_write(chip->rm_fields[F_TE], en ? 1 : 0);
}

static int rt9471_enable_hz(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret;

	ret = regmap_field_write(chip->rm_fields[F_HZ], en ? 1 : 0);
	if (!ret && !en)
		rt9471_on_hz_cleared(chip);
	return ret;
}

static int rt9471_enable_otg(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret;

	mutex_lock(&chip->lock);
	if (en) {
		cancel_delayed_work(&chip->bc12_work);
		cancel_delayed_work(&chip->sdp_retry_work);
		regmap_field_write(chip->rm_fields[F_BC12_EN], 0);
		regmap_field_write(chip->rm_fields[F_HZ], 0);
		chip->bc12_en = false;
		chip->bc12_retry_cnt = 0;
		chip->online = false;
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		chip->psy_desc.type = chip->psy_type;
		chip->otg_en = true;
		/* Ensure 5.00V boost target (sel=1: 4.85V + 0.15V) */
		regmap_update_bits(chip->regmap, RT9471_REG_OTGCFG,
				   RT9471_OTGCV_MASK, 1 << 6);
		ret = regmap_update_bits(chip->regmap, RT9471_REG_FUNC,
					 RT9471_OTGEN_MASK, RT9471_OTGEN_MASK);
		if (ret)
			chip->otg_en = false;
	} else {
		ret = regmap_update_bits(chip->regmap, RT9471_REG_FUNC,
					 RT9471_OTGEN_MASK, 0);
		chip->otg_en = false;
	}
	mutex_unlock(&chip->lock);
	return ret;
}

static int rt9471_is_otg_enabled(struct charger_device *chg_dev, bool *en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_read(chip->regmap, RT9471_REG_FUNC, &val);
	if (!ret)
		*en = !!(val & RT9471_OTGEN_MASK);
	return ret;
}

static int rt9471_set_boost_current_limit(struct charger_device *chg_dev, u32 uA)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return regmap_update_bits(chip->regmap, RT9471_REG_OTGCFG,
				  RT9471_OTGCC_MASK, (uA >= 1200000) ? RT9471_OTGCC_MASK : 0);
}

static int rt9471_trigger_bc12_i2c(struct rt9471_chip *chip)
{
	struct i2c_client *client = chip->client;
	unsigned int val = 0;
	u8 clr_buf[2], set_buf[2];
	struct i2c_msg msgs[2];
	int ret;

	ret = regmap_read(chip->regmap, RT9471_REG_DPDMDET, &val);
	if (ret)
		return ret;

	/* Match stock rt9471.ko __rt9471_enable_bc12(): clear then set bit 7 atomically. */
	clr_buf[0] = RT9471_REG_DPDMDET;
	clr_buf[1] = (u8)(val & 0x7f);
	set_buf[0] = RT9471_REG_DPDMDET;
	set_buf[1] = (u8)(val | 0x80);

	msgs[0].addr = client->addr;
	msgs[0].flags = 0;
	msgs[0].len = sizeof(clr_buf);
	msgs[0].buf = clr_buf;
	msgs[1].addr = client->addr;
	msgs[1].flags = 0;
	msgs[1].len = sizeof(set_buf);
	msgs[1].buf = set_buf;

	ret = i2c_transfer(client->adapter, msgs, ARRAY_SIZE(msgs));
	if (ret == ARRAY_SIZE(msgs))
		return 0;
	return ret < 0 ? ret : -EIO;
}

static int rt9471_read_pmic_vbus_mv(void)
{
	struct power_supply *ctd_psy;
	union power_supply_propval val = { 0 };
	int ret;

	ctd_psy = power_supply_get_by_name("mtk_charger_type");
	if (!ctd_psy)
		return -ENODEV;
	ret = power_supply_get_property(ctd_psy, POWER_SUPPLY_PROP_VOLTAGE_NOW, &val);
	power_supply_put(ctd_psy);
	return ret < 0 ? ret : val.intval;
}

static bool rt9471_vbus_online(struct rt9471_chip *chip)
{
	unsigned int vbus_gd = 0, hz = 0, func = 0;

	/* Never treat our own 5V OTG boost as an external charger plug-in. */
	if (chip->otg_en)
		return false;
	if (regmap_field_read(chip->rm_fields[F_ST_VBUS_GD], &vbus_gd) != 0)
		return chip->online;
	if (vbus_gd) {
		if (regmap_read(chip->regmap, RT9471_REG_FUNC, &func) == 0 &&
		    (func & RT9471_OTGEN_MASK))
			return false;
		return true;
	}
	/*
	 * On RT9471 silicon, setting F_HZ=1 during PE5/RFC handoff clears
	 * F_ST_VBUS_GD even while VBUS stays at 5-11 V. Keep reporting online
	 * while chip->online && F_HZ=1 ONLY if pmic_vbus ADC confirms VBUS is
	 * still present (>= 2500 mV) or unreadable, so real unplug (e.g. 9 mV)
	 * can never deadlock online=1 after mtk_charger_plug_out() re-sets F_HZ=1.
	 */
	if (chip->online &&
	    regmap_field_read(chip->rm_fields[F_HZ], &hz) == 0 && hz) {
		int vbus_mv = rt9471_read_pmic_vbus_mv();

		if (vbus_mv >= 0 && vbus_mv < 2500)
			return false;
		return true;
	}
	return false;
}

static void rt9471_reset_port_state_locked(struct rt9471_chip *chip)
{
	bool was_en = chip->bc12_en;

	regmap_field_write(chip->rm_fields[F_BC12_EN], 0);
	chip->bc12_en = false;
	chip->bc12_retry_cnt = 0;
	chip->online = false;
	chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
	chip->psy_type = POWER_SUPPLY_TYPE_USB;
	chip->psy_desc.type = chip->psy_type;
	if (was_en && chip->usb_phy)
		phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
				 PHY_MODE_BC11_CLR);
}

static int rt9471_enable_chg_type_det(struct charger_device *chg_dev, bool en)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret = 0;

	mutex_lock(&chip->lock);
	if (en) {
		chip->online = rt9471_vbus_online(chip);

		/* Never assert BC11_SET (stealing D+/D- from MUSB) when VBUS is absent. */
		if (!chip->online) {
			mutex_unlock(&chip->lock);
			return 0;
		}

		/*
		 * Both mtk_ctd and rt_pd_manager assert ONLINE=1 on Type-C attach,
		 * and mtk_ctd repeats it after PD negotiation. Avoid toggling
		 * PHY_MODE_BC11_SET or re-running BC1.2 while detection is active
		 * or a valid port type is already latched (especially DCP, whose
		 * D+/D- lines may be muxed to the charge pump for RFC).
		 */
		if (chip->bc12_en) {
			mutex_unlock(&chip->lock);
			return 0;
		}
		if (chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_SDP ||
		    chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_CDP ||
		    chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_DCP ||
		    chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_APPLE_BRICK_ID) {
			mutex_unlock(&chip->lock);
			return 0;
		}

		if (chip->usb_phy) {
			phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
					 PHY_MODE_BC11_SET);
			usleep_range(5000, 10000);
		}
		ret = rt9471_trigger_bc12_i2c(chip);
		if (!ret) {
			chip->bc12_en = true;
			mod_delayed_work(system_wq, &chip->bc12_work,
					 msecs_to_jiffies(1000));
		} else if (chip->usb_phy) {
			phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
					 PHY_MODE_BC11_CLR);
		}
	} else {
		cancel_delayed_work(&chip->bc12_work);
		cancel_delayed_work(&chip->sdp_retry_work);
		chip->bc12_retry_cnt = 0;
		ret = regmap_field_write(chip->rm_fields[F_BC12_EN], 0);
		chip->bc12_en = false;
		if (chip->usb_phy)
			phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
					 PHY_MODE_BC11_CLR);
	}
	mutex_unlock(&chip->lock);

	return ret;
}

static int rt9471_reset_eoc_state(struct charger_device *chg_dev)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	int ret;

	ret = regmap_field_write(chip->rm_fields[F_EOC_RST], 1);
	if (ret)
		return ret;
	udelay(100);
	return regmap_field_write(chip->rm_fields[F_EOC_RST], 0);
}

static int rt9471_is_charging_done(struct charger_device *chg_dev, bool *done)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int val = 0;
	int ret;

	ret = regmap_field_read(chip->rm_fields[F_ST_CHG_DONE], &val);
	if (!ret)
		*done = !!val;
	return ret;
}

static int rt9471_set_vac_ovp(struct charger_device *chg_dev, u32 uV)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);

	return rt9471_set_vac_ovp_val(chip, uV);
}

static int rt9471_dump_registers(struct charger_device *chg_dev)
{
	struct rt9471_chip *chip = charger_dev_get_drvdata(chg_dev);
	unsigned int reg, val;

	for (reg = 0x00; reg <= 0x12; reg++) {
		if (regmap_read(chip->regmap, reg, &val) == 0)
			dev_info(chip->dev, "reg[0x%02x] = 0x%02x\n", reg, val);
	}
	return 0;
}

static const struct charger_ops rt9471_chg_ops = {
	.plug_in = rt9471_plug_in,
	.plug_out = rt9471_plug_out,
	.enable = rt9471_enable,
	.is_enabled = rt9471_is_enabled,
	.enable_chip = rt9471_enable_chip,
	.is_chip_enabled = rt9471_is_chip_enabled,
	.get_charging_current = rt9471_get_ichg,
	.set_charging_current = rt9471_set_ichg,
	.get_min_charging_current = rt9471_get_min_ichg,
	.set_constant_voltage = rt9471_set_cv,
	.get_constant_voltage = rt9471_get_cv,
	.get_input_current = rt9471_get_aicr,
	.set_input_current = rt9471_set_aicr,
	.get_min_input_current = rt9471_get_min_aicr,
	.get_eoc_current = rt9471_get_ieoc,
	.set_eoc_current = rt9471_set_ieoc,
	.kick_wdt = rt9471_kick_wdt,
	.set_mivr = rt9471_set_mivr,
	.get_mivr = rt9471_get_mivr,
	.get_mivr_state = rt9471_get_mivr_state,
	.enable_powerpath = rt9471_enable_powerpath,
	.is_powerpath_enabled = rt9471_is_powerpath_enabled,
	.enable_safety_timer = rt9471_enable_safety_timer,
	.is_safety_timer_enabled = rt9471_is_safety_timer_enabled,
	.enable_termination = rt9471_enable_te,
	.enable_hz = rt9471_enable_hz,
	.enable_otg = rt9471_enable_otg,
	.is_otg_enabled = rt9471_is_otg_enabled,
	.set_boost_current_limit = rt9471_set_boost_current_limit,
	.enable_chg_type_det = rt9471_enable_chg_type_det,
	.reset_eoc_state = rt9471_reset_eoc_state,
	.is_charging_done = rt9471_is_charging_done,
	.set_vac_ovp = rt9471_set_vac_ovp,
	.dump_registers = rt9471_dump_registers,
};

/* ---------------- OTG Regulator ---------------- */

static int rt9471_otg_set_current_limit(struct regulator_dev *rdev,
					int min_uA, int max_uA)
{
	struct rt9471_chip *chip = rdev_get_drvdata(rdev);

	return rt9471_set_boost_current_limit(chip->chg_dev, max_uA);
}

static int rt9471_otg_get_current_limit(struct regulator_dev *rdev)
{
	struct rt9471_chip *chip = rdev_get_drvdata(rdev);
	unsigned int val = 0;
	int ret;

	ret = regmap_read(chip->regmap, RT9471_REG_OTGCFG, &val);
	if (ret)
		return ret;
	return (val & RT9471_OTGCC_MASK) ? 1200000 : 500000;
}

static const struct regulator_ops rt9471_otg_ops = {
	.enable = regulator_enable_regmap,
	.disable = regulator_disable_regmap,
	.is_enabled = regulator_is_enabled_regmap,
	.list_voltage = regulator_list_voltage_linear,
	.set_voltage_sel = regulator_set_voltage_sel_regmap,
	.get_voltage_sel = regulator_get_voltage_sel_regmap,
	.set_current_limit = rt9471_otg_set_current_limit,
	.get_current_limit = rt9471_otg_get_current_limit,
};

static const struct regulator_desc rt9471_otg_rdesc = {
	.name = "usb-otg-vbus",
	.of_match = "usb-otg-vbus",
	.ops = &rt9471_otg_ops,
	.type = REGULATOR_VOLTAGE,
	.owner = THIS_MODULE,
	.min_uV = RT9471_OTGCV_MINUV,
	.uV_step = RT9471_OTGCV_STEPUV,
	.n_voltages = RT9471_NUM_VOTG,
	.vsel_reg = RT9471_REG_OTGCFG,
	.vsel_mask = RT9471_OTGCV_MASK,
	.enable_reg = RT9471_REG_FUNC,
	.enable_mask = RT9471_OTGEN_MASK,
};

/* ---------------- Power Supply ---------------- */

static enum power_supply_property rt9471_psy_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_TYPE,
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE,
	POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT,
	POWER_SUPPLY_PROP_USB_TYPE,
	POWER_SUPPLY_PROP_MANUFACTURER,
};

static int rt9471_psy_get_prop(struct power_supply *psy,
			       enum power_supply_property psp,
			       union power_supply_propval *val)
{
	struct rt9471_chip *chip = power_supply_get_drvdata(psy);
	unsigned int regval = 0;
	u32 tmp = 0;
	int ret = 0;

	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = rt9471_vbus_online(chip) ? 1 : 0;
		break;
	case POWER_SUPPLY_PROP_TYPE:
		val->intval = chip->psy_type ? chip->psy_type :
					       POWER_SUPPLY_TYPE_USB;
		break;
	case POWER_SUPPLY_PROP_STATUS:
		ret = regmap_field_read(chip->rm_fields[F_IC_STAT], &regval);
		if (ret)
			break;
		switch (regval) {
		case RT9471_ICSTAT_TRICKLECHG:
		case RT9471_ICSTAT_PRECHG:
		case RT9471_ICSTAT_FASTCHG:
		case RT9471_ICSTAT_IEOC:
		case RT9471_ICSTAT_BGCHG:
			val->intval = POWER_SUPPLY_STATUS_CHARGING;
			break;
		case RT9471_ICSTAT_CHGDONE:
			val->intval = POWER_SUPPLY_STATUS_FULL;
			break;
		case RT9471_ICSTAT_VBUSRDY:
			val->intval = POWER_SUPPLY_STATUS_NOT_CHARGING;
			break;
		default:
			val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
			break;
		}
		break;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT:
		ret = rt9471_get_field_range(chip, F_ICHG_REG, RT9471_RANGE_ICHG, &tmp);
		val->intval = tmp;
		break;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE:
		ret = rt9471_get_field_range(chip, F_VBAT_REG, RT9471_RANGE_VCHG, &tmp);
		val->intval = tmp;
		break;
	case POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT:
		ret = rt9471_get_field_range(chip, F_AICR, RT9471_RANGE_AICR, &tmp);
		val->intval = tmp;
		break;
	case POWER_SUPPLY_PROP_USB_TYPE:
		val->intval = chip->psy_usb_type;
		break;
	case POWER_SUPPLY_PROP_MANUFACTURER:
		val->strval = "Richtek";
		break;
	default:
		return -EINVAL;
	}
	return ret;
}

static int rt9471_psy_set_prop(struct power_supply *psy,
			       enum power_supply_property psp,
			       const union power_supply_propval *val)
{
	struct rt9471_chip *chip = power_supply_get_drvdata(psy);

	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		if (val->intval)
			return rt9471_enable_chg_type_det(chip->chg_dev, true);
		mutex_lock(&chip->lock);
		if (rt9471_vbus_online(chip)) {
			chip->online = true;
			mutex_unlock(&chip->lock);
			dev_info_ratelimited(chip->dev,
				"ignoring stale ONLINE=0 while online/HZ\n");
			return 0;
		}
		chip->online = false;
		chip->bc12_retry_cnt = 0;
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		chip->psy_desc.type = chip->psy_type;
		mutex_unlock(&chip->lock);
		rt9471_enable_chg_type_det(chip->chg_dev, false);
		if (chip->psy)
			power_supply_changed(chip->psy);
		return 0;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT:
		return rt9471_set_field_range(chip, F_ICHG_REG,
					      RT9471_RANGE_ICHG, val->intval);
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE:
		return rt9471_set_field_range(chip, F_VBAT_REG,
					      RT9471_RANGE_VCHG, val->intval);
	case POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT:
		return rt9471_set_field_range(chip, F_AICR,
					      RT9471_RANGE_AICR, val->intval);
	default:
		return -EINVAL;
	}
}

static int rt9471_psy_prop_writeable(struct power_supply *psy,
				     enum power_supply_property psp)
{
	return psp == POWER_SUPPLY_PROP_ONLINE ||
	       psp == POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT ||
	       psp == POWER_SUPPLY_PROP_CONSTANT_CHARGE_VOLTAGE ||
	       psp == POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT;
}

/* ---------------- IRQ handler ---------------- */

static void rt9471_update_usb_type(struct rt9471_chip *chip)
{
	unsigned int port_stat = 0, hz = 0;

	if (regmap_field_read(chip->rm_fields[F_PORT_STAT], &port_stat))
		return;
	regmap_field_read(chip->rm_fields[F_HZ], &hz);

	switch (port_stat) {
	case RT9471_PORTSTAT_NSTD:
	case RT9471_PORTSTAT_SDP:
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_SDP;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		break;
	case RT9471_PORTSTAT_CDP:
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_CDP;
		chip->psy_type = POWER_SUPPLY_TYPE_USB_CDP;
		break;
	case RT9471_PORTSTAT_DCP:
	case RT9471_PORTSTAT_SAMSUNG_10W:
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_DCP;
		chip->psy_type = POWER_SUPPLY_TYPE_USB_DCP;
		break;
	case RT9471_PORTSTAT_APPLE_5W:
	case RT9471_PORTSTAT_APPLE_10W:
	case RT9471_PORTSTAT_APPLE_12W:
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_APPLE_BRICK_ID;
		chip->psy_type = POWER_SUPPLY_TYPE_USB_DCP;
		break;
	default:
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		break;
	}
	chip->psy_desc.type = chip->psy_type;
	dev_info(chip->dev, "BC1.2 port_stat=%u -> type=%d usb_type=%d retry=%d hz=%u\n",
		 port_stat, chip->psy_type, chip->psy_usb_type,
		 chip->bc12_retry_cnt, hz);
}

static void rt9471_finish_bc12(struct rt9471_chip *chip, bool from_work)
{
	bool was_en;
	enum power_supply_usb_type usb_type;

	mutex_lock(&chip->lock);
	if (from_work && !chip->bc12_en) {
		mutex_unlock(&chip->lock);
		return;
	}
	if (from_work) {
		unsigned int stat0 = 0, icstat = 0;

		regmap_read(chip->regmap, RT9471_REG_STAT0, &stat0);
		regmap_read(chip->regmap, RT9471_REG_ICSTAT, &icstat);
		dev_info(chip->dev, "BC1.2 fallback sync stat0=0x%02x icstat=0x%02x\n",
			 stat0, icstat);
	}

	rt9471_update_usb_type(chip);
	usb_type = chip->psy_usb_type;
	regmap_field_write(chip->rm_fields[F_BC12_EN], 0);
	was_en = chip->bc12_en;
	chip->bc12_en = false;
	if (was_en && chip->usb_phy)
		phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
				 PHY_MODE_BC11_CLR);

	if (chip->online && usb_type == POWER_SUPPLY_USB_TYPE_UNKNOWN) {
		unsigned int delay_ms = (chip->bc12_retry_cnt < RT9471_BC12_MAX_SDP_RETRIES) ?
					rt9471_sdp_retry_ms[chip->bc12_retry_cnt] : 5000;

		mod_delayed_work(system_wq, &chip->sdp_retry_work,
				 msecs_to_jiffies(delay_ms));
	} else if (chip->online && usb_type == POWER_SUPPLY_USB_TYPE_SDP &&
		   chip->bc12_retry_cnt < RT9471_BC12_MAX_SDP_RETRIES) {
		mod_delayed_work(system_wq, &chip->sdp_retry_work,
				 msecs_to_jiffies(rt9471_sdp_retry_ms[chip->bc12_retry_cnt]));
	} else if (usb_type != POWER_SUPPLY_USB_TYPE_SDP) {
		chip->bc12_retry_cnt = 0;
		cancel_delayed_work(&chip->sdp_retry_work);
	}
	mutex_unlock(&chip->lock);

	if (chip->chg_dev)
		charger_dev_notify(chip->chg_dev, CHARGER_DEV_NOTIFY_CTD_DONE);
	if (chip->psy)
		power_supply_changed(chip->psy);
}

static void rt9471_sdp_retry_work_fn(struct work_struct *work)
{
	struct rt9471_chip *chip =
		container_of(work, struct rt9471_chip, sdp_retry_work.work);
	unsigned int hz = 0;
	int ret;

	mutex_lock(&chip->lock);
	chip->online = rt9471_vbus_online(chip);
	if (!chip->online || chip->bc12_en) {
		mutex_unlock(&chip->lock);
		return;
	}
	if (chip->psy_usb_type != POWER_SUPPLY_USB_TYPE_SDP &&
	    chip->psy_usb_type != POWER_SUPPLY_USB_TYPE_UNKNOWN) {
		mutex_unlock(&chip->lock);
		return;
	}
	if (regmap_field_read(chip->rm_fields[F_HZ], &hz) == 0 && hz) {
		dev_info(chip->dev, "BC1.2 SDP retry skipped: F_HZ=1\n");
		mutex_unlock(&chip->lock);
		return;
	}
	if (mtk_musb_is_host_configured()) {
		dev_info(chip->dev, "BC1.2 SDP retry skipped: USB host configured\n");
		chip->bc12_retry_cnt = RT9471_BC12_MAX_SDP_RETRIES;
		mutex_unlock(&chip->lock);
		return;
	}
	if (chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_SDP &&
	    chip->bc12_retry_cnt >= RT9471_BC12_MAX_SDP_RETRIES) {
		mutex_unlock(&chip->lock);
		return;
	}
	if (chip->bc12_retry_cnt < RT9471_BC12_MAX_SDP_RETRIES)
		chip->bc12_retry_cnt++;
	dev_info(chip->dev, "BC1.2 retrying usb_type=%d (attempt %d/%d)\n",
		 chip->psy_usb_type, chip->bc12_retry_cnt,
		 RT9471_BC12_MAX_SDP_RETRIES);
	if (chip->usb_phy) {
		phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
				 PHY_MODE_BC11_SET);
		usleep_range(5000, 10000);
	}
	ret = rt9471_trigger_bc12_i2c(chip);
	if (!ret) {
		chip->bc12_en = true;
		mod_delayed_work(system_wq, &chip->bc12_work,
				 msecs_to_jiffies(1000));
	} else if (chip->usb_phy) {
		phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
				 PHY_MODE_BC11_CLR);
	}
	mutex_unlock(&chip->lock);
}

static void rt9471_bc12_work_fn(struct work_struct *work)
{
	struct rt9471_chip *chip =
		container_of(work, struct rt9471_chip, bc12_work.work);

	rt9471_finish_bc12(chip, true);
}

static irqreturn_t rt9471_irq_handler(int irq, void *data)
{
	struct rt9471_chip *chip = data;
	u8 irqs[RT9471_NUM_IRQ_REGS] = { 0 };
	bool prev_online = chip->online;
	bool bc12_done;
	bool real_detach;

	if (regmap_bulk_read(chip->regmap, RT9471_REG_IRQ0, irqs, sizeof(irqs)) < 0)
		return IRQ_HANDLED;

	mutex_lock(&chip->lock);
	prev_online = chip->online;
	chip->online = rt9471_vbus_online(chip);
	/* Ignore spurious detach when F_HZ=1 keeps chip->online latched true. */
	real_detach = !chip->online && ((irqs[0] & BIT(1)) || prev_online);

	bc12_done = !!(irqs[0] & BIT(0));
	if (chip->online != prev_online || bc12_done || (irqs[0] & BIT(1))) {
		dev_info(chip->dev, "irq online %d->%d irq=%*ph\n",
			 prev_online, chip->online, (int)sizeof(irqs), irqs);
	}
	if (real_detach) { /* DETACH / VBUS drop */
		chip->bc12_retry_cnt = 0;
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		chip->psy_desc.type = chip->psy_type;
	} else if ((irqs[0] & BIT(7)) && chip->online && !bc12_done &&
		   (!prev_online || (irqs[0] & BIT(1)))) { /* VBUS_GD rise or coalesced replug */
		chip->bc12_retry_cnt = 0;
		chip->psy_usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;
		chip->psy_type = POWER_SUPPLY_TYPE_USB;
		chip->psy_desc.type = chip->psy_type;
	}
	mutex_unlock(&chip->lock);

	if (bc12_done) { /* BC12_DONE */
		cancel_delayed_work(&chip->bc12_work);
		rt9471_finish_bc12(chip, false);
	}
	if (real_detach) { /* DETACH / VBUS drop */
		rt9471_enable_chg_type_det(chip->chg_dev, false);
	} else if ((irqs[0] & BIT(7)) && chip->online && !bc12_done) { /* VBUS_GD rise / replug */
		bool have_type;

		mutex_lock(&chip->lock);
		have_type = (chip->psy_usb_type != POWER_SUPPLY_USB_TYPE_UNKNOWN);
		mutex_unlock(&chip->lock);
		if (irqs[0] & BIT(1)) {
			cancel_delayed_work(&chip->bc12_work);
			rt9471_enable_chg_type_det(chip->chg_dev, false);
		}
		if (!have_type)
			rt9471_enable_chg_type_det(chip->chg_dev, true);
	}
	if (irqs[0] & BIT(3)) { /* CHG_DONE */
		if (chip->chg_dev)
			charger_dev_notify(chip->chg_dev, CHARGER_DEV_NOTIFY_EOC);
	}
	if (irqs[0] & BIT(2)) { /* RECHG */
		if (chip->chg_dev)
			charger_dev_notify(chip->chg_dev, CHARGER_DEV_NOTIFY_RECHG);
	}
	if (irqs[1] & BIT(1)) { /* BATOV */
		if (chip->chg_dev)
			charger_dev_notify(chip->chg_dev, CHARGER_DEV_NOTIFY_BAT_OVP);
	}
	if (irqs[3] & BIT(6)) { /* VAC_OV */
		if (chip->chg_dev)
			charger_dev_notify(chip->chg_dev, CHARGER_DEV_NOTIFY_VBUS_OVP);
	}

	if (chip->psy)
		power_supply_changed(chip->psy);

	return IRQ_HANDLED;
}

/* ---------------- DT & Probe ---------------- */

static void rt9471_parse_dt(struct rt9471_chip *chip)
{
	struct device_node *np = chip->dev->of_node;
	struct device_node *child = of_get_child_by_name(np, "rt9471");
	struct device_node *cfg = child ? child : np;

	chip->desc.chg_name = "primary_chg";
	chip->desc.chg_alias_name = "rt9471_chg";
	chip->desc.vac_ovp = 14000000;
	chip->desc.mivr = 4400000;
	chip->desc.aicr = 500000;
	chip->desc.cv = 4450000;
	chip->desc.ichg = 1500000;
	chip->desc.ieoc = 350000;
	chip->desc.safe_tmr = 10;
	chip->desc.wdt = 40;

	of_property_read_string(cfg, "chg_name", &chip->desc.chg_name);
	of_property_read_string(cfg, "chg_alias_name", &chip->desc.chg_alias_name);
	of_property_read_u32(cfg, "vac_ovp", &chip->desc.vac_ovp);
	of_property_read_u32(cfg, "mivr", &chip->desc.mivr);
	of_property_read_u32(cfg, "aicr", &chip->desc.aicr);
	of_property_read_u32(cfg, "cv", &chip->desc.cv);
	of_property_read_u32(cfg, "ichg", &chip->desc.ichg);
	of_property_read_u32(cfg, "ieoc", &chip->desc.ieoc);
	of_property_read_u32(cfg, "safe_tmr", &chip->desc.safe_tmr);
	of_property_read_u32(cfg, "wdt", &chip->desc.wdt);
	chip->desc.en_safe_tmr = of_property_read_bool(cfg, "en_safe_tmr");
	chip->desc.en_te = of_property_read_bool(cfg, "en_te");
	chip->desc.en_qon_rst = of_property_read_bool(cfg, "en_qon_rst");

	chip->hvdcp20_dp_gpio = of_get_named_gpio(np, "hvdcp20_dp_gpio", 0);
	chip->tc30_dm_gpio = of_get_named_gpio(np, "tc30_dm_gpio", 0);

	if (child)
		of_node_put(child);
}

static int rt9471_hw_init(struct rt9471_chip *chip)
{
	int ret;

	ret = rt9471_set_vac_ovp_val(chip, chip->desc.vac_ovp);
	if (ret)
		return ret;
	ret = rt9471_set_field_range(chip, F_MIVR, RT9471_RANGE_MIVR, chip->desc.mivr);
	if (ret)
		return ret;
	ret = rt9471_set_field_range(chip, F_AICR, RT9471_RANGE_AICR, chip->desc.aicr);
	if (ret)
		return ret;
	ret = rt9471_set_field_range(chip, F_VBAT_REG, RT9471_RANGE_VCHG, chip->desc.cv);
	if (ret)
		return ret;
	ret = rt9471_set_field_range(chip, F_ICHG_REG, RT9471_RANGE_ICHG, chip->desc.ichg);
	if (ret)
		return ret;
	ret = rt9471_set_field_range(chip, F_IEOC_CHG, RT9471_RANGE_IEOC, chip->desc.ieoc);
	if (ret)
		return ret;
	ret = rt9471_set_safe_tmr(chip, chip->desc.safe_tmr, chip->desc.en_safe_tmr);
	if (ret)
		return ret;
	ret = regmap_field_write(chip->rm_fields[F_TE], chip->desc.en_te ? 1 : 0);
	if (ret)
		return ret;
	ret = regmap_update_bits(chip->regmap, RT9471_REG_TOP,
				 RT9471_QON_RST_EN_MASK,
				 chip->desc.en_qon_rst ? RT9471_QON_RST_EN_MASK : 0);
	if (ret)
		return ret;
	ret = regmap_field_write(chip->rm_fields[F_AICC_EN], 0);
	if (ret)
		return ret;
	ret = regmap_field_write(chip->rm_fields[F_HZ], 0);
	if (ret)
		return ret;
	ret = regmap_field_write(chip->rm_fields[F_CHG_EN], 1);
	if (ret)
		return ret;
	ret = regmap_write(chip->regmap, RT9471_REG_DPDMDET, 0x31);
	if (ret)
		return ret;

	return rt9471_set_wdt(chip, 0);
}

static int rt9471_probe(struct i2c_client *client)
{
	struct rt9471_chip *chip;
	struct regulator_config rcfg = {};
	struct power_supply_config psy_cfg = {};
	struct device_node *child;
	unsigned int dev_id = 0, stat0 = 0, icstat = 0, func = 0, ibus = 0, vbus = 0;
	u8 irqs[RT9471_NUM_IRQ_REGS] = { 0 };
	static const u8 mask_init[RT9471_NUM_IRQ_REGS] = { 0x70, 0xFD, 0xFF, 0xBF };
	int ret, i;

	chip = devm_kzalloc(&client->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	chip->dev = &client->dev;
	chip->client = client;
	chip->psy_type = POWER_SUPPLY_TYPE_USB;
	mutex_init(&chip->lock);
	INIT_DELAYED_WORK(&chip->bc12_work, rt9471_bc12_work_fn);
	INIT_DELAYED_WORK(&chip->sdp_retry_work, rt9471_sdp_retry_work_fn);
	i2c_set_clientdata(client, chip);

	chip->regmap = devm_regmap_init_i2c(client, &rt9471_regmap_config);
	if (IS_ERR(chip->regmap))
		return dev_err_probe(chip->dev, PTR_ERR(chip->regmap),
				     "failed to init regmap\n");

	for (i = 0; i < F_MAX_FIELDS; i++) {
		chip->rm_fields[i] = devm_regmap_field_alloc(chip->dev, chip->regmap,
							     rt9471_reg_fields[i]);
		if (IS_ERR(chip->rm_fields[i]))
			return dev_err_probe(chip->dev, PTR_ERR(chip->rm_fields[i]),
					     "failed to alloc regmap field %d\n", i);
	}

	ret = regmap_field_read(chip->rm_fields[F_DEVICE_ID], &dev_id);
	if (ret)
		return dev_err_probe(chip->dev, ret, "failed to read RT9471 device ID\n");

	if (dev_id != RT9470_DEVID && dev_id != RT9470D_DEVID &&
	    dev_id != RT9471_DEVID && dev_id != RT9471D_DEVID) {
		dev_err(chip->dev, "unexpected RT9471 device ID: 0x%02x\n", dev_id);
		return -ENODEV;
	}
	chip->dev_id = dev_id;
	dev_info(chip->dev, "RT947x detected (dev_id=0x%02x, addr=0x%02x)\n",
		 dev_id, client->addr);

	rt9471_parse_dt(chip);

	chip->usb_phy = devm_phy_optional_get(chip->dev, "usb2-phy");
	if (IS_ERR(chip->usb_phy)) {
		dev_warn(chip->dev, "usb2-phy unavailable (%ld), continuing without BC1.1 PHY hook\n",
			 PTR_ERR(chip->usb_phy));
		chip->usb_phy = NULL;
	}

	ret = rt9471_hw_init(chip);
	if (ret)
		dev_warn(chip->dev, "rt9471_hw_init failed: %d\n", ret);

	chip->chg_props.alias_name = chip->desc.chg_alias_name;
	chip->chg_dev = charger_device_register(chip->desc.chg_name, chip->dev,
						chip, &rt9471_chg_ops,
						&chip->chg_props);
	if (IS_ERR_OR_NULL(chip->chg_dev)) {
		ret = IS_ERR(chip->chg_dev) ? PTR_ERR(chip->chg_dev) : -ENODEV;
		return dev_err_probe(chip->dev, ret,
				     "failed to register charger device '%s'\n",
				     chip->desc.chg_name);
	}

	chip->psy_desc.name = "charger";
	chip->psy_desc.type = POWER_SUPPLY_TYPE_USB;
	chip->psy_desc.usb_types = BIT(POWER_SUPPLY_USB_TYPE_UNKNOWN) |
				   BIT(POWER_SUPPLY_USB_TYPE_SDP) |
				   BIT(POWER_SUPPLY_USB_TYPE_CDP) |
				   BIT(POWER_SUPPLY_USB_TYPE_DCP) |
				   BIT(POWER_SUPPLY_USB_TYPE_APPLE_BRICK_ID);
	chip->psy_desc.properties = rt9471_psy_props;
	chip->psy_desc.num_properties = ARRAY_SIZE(rt9471_psy_props);
	chip->psy_desc.get_property = rt9471_psy_get_prop;
	chip->psy_desc.set_property = rt9471_psy_set_prop;
	chip->psy_desc.property_is_writeable = rt9471_psy_prop_writeable;

	psy_cfg.drv_data = chip;
	psy_cfg.fwnode = of_fwnode_handle(chip->dev->of_node);
	chip->psy = devm_power_supply_register(chip->dev, &chip->psy_desc, &psy_cfg);
	if (IS_ERR(chip->psy)) {
		dev_warn(chip->dev, "power_supply register failed: %ld\n",
			 PTR_ERR(chip->psy));
		chip->psy = NULL;
	}

	child = of_get_child_by_name(chip->dev->of_node, "rt9471");
	rcfg.dev = chip->dev;
	rcfg.regmap = chip->regmap;
	rcfg.driver_data = chip;
	if (child) {
		struct device_node *otg_np = of_get_child_by_name(child, "usb-otg-vbus");

		if (otg_np) {
			rcfg.of_node = otg_np;
			rcfg.init_data = of_get_regulator_init_data(chip->dev, otg_np,
								    &rt9471_otg_rdesc);
		}
		of_node_put(child);
	}
	chip->otg_rdev = devm_regulator_register(chip->dev, &rt9471_otg_rdesc, &rcfg);
	if (IS_ERR(chip->otg_rdev))
		dev_warn(chip->dev, "otg regulator register failed: %ld\n",
			 PTR_ERR(chip->otg_rdev));

	/* Clear stale latched IRQs and unmask handled charging/BC1.2 IRQs */
	regmap_bulk_read(chip->regmap, RT9471_REG_IRQ0, irqs, sizeof(irqs));
	regmap_bulk_write(chip->regmap, RT9471_REG_MASK0, mask_init, sizeof(mask_init));
	regmap_read(chip->regmap, RT9471_REG_STAT0, &stat0);
	regmap_read(chip->regmap, RT9471_REG_ICSTAT, &icstat);
	regmap_read(chip->regmap, RT9471_REG_FUNC, &func);
	regmap_read(chip->regmap, RT9471_REG_IBUS, &ibus);
	regmap_read(chip->regmap, RT9471_REG_VBUS, &vbus);
	chip->online = !!(stat0 & BIT(7));
	if (chip->online)
		rt9471_update_usb_type(chip);
	dev_info(chip->dev,
		 "init stat0=0x%02x icstat=0x%02x func=0x%02x ibus=0x%02x vbus=0x%02x irq=%*ph\n",
		 stat0, icstat, func, ibus, vbus, (int)sizeof(irqs), irqs);

	if (client->irq > 0) {
		ret = devm_request_threaded_irq(chip->dev, client->irq, NULL,
						rt9471_irq_handler,
						IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
						"rt9471_irq", chip);
		if (ret)
			dev_warn(chip->dev, "request irq %d failed: %d\n",
				 client->irq, ret);
	}

	if (chip->online && chip->psy_usb_type == POWER_SUPPLY_USB_TYPE_UNKNOWN)
		rt9471_enable_chg_type_det(chip->chg_dev, true);
	else
		regmap_field_write(chip->rm_fields[F_BC12_EN], 0);

	dev_info(chip->dev, "RT9471 MTK charger '%s' probed successfully\n",
		 chip->desc.chg_name);
	return 0;
}

static void rt9471_remove(struct i2c_client *client)
{
	struct rt9471_chip *chip = i2c_get_clientdata(client);

	if (chip) {
		cancel_delayed_work_sync(&chip->bc12_work);
		cancel_delayed_work_sync(&chip->sdp_retry_work);
		if (chip->chg_dev)
			charger_device_unregister(chip->chg_dev);
	}
}

static void rt9471_shutdown(struct i2c_client *client)
{
	struct rt9471_chip *chip = i2c_get_clientdata(client);

	if (!chip)
		return;
	if (client->irq > 0)
		disable_irq(client->irq);
	cancel_delayed_work_sync(&chip->bc12_work);
	cancel_delayed_work_sync(&chip->sdp_retry_work);
	mutex_lock(&chip->lock);
	regmap_field_write(chip->rm_fields[F_BC12_EN], 0);
	chip->bc12_en = false;
	if (chip->usb_phy)
		phy_set_mode_ext(chip->usb_phy, PHY_MODE_USB_DEVICE,
				 PHY_MODE_BC11_CLR);
	mutex_unlock(&chip->lock);
}

static const struct i2c_device_id rt9471_i2c_id[] = {
	{ "rt9470", 0 },
	{ "rt9471", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, rt9471_i2c_id);

static const struct of_device_id rt9471_of_match[] = {
	{ .compatible = "richtek,rt9470" },
	{ .compatible = "richtek,rt9471" },
	{ .compatible = "richtek,swchg" },
	{ }
};
MODULE_DEVICE_TABLE(of, rt9471_of_match);

static struct i2c_driver rt9471_i2c_driver = {
	.probe = rt9471_probe,
	.remove = rt9471_remove,
	.shutdown = rt9471_shutdown,
	.id_table = rt9471_i2c_id,
	.driver = {
		.name = "rt9471",
		.of_match_table = rt9471_of_match,
	},
};

module_i2c_driver(rt9471_i2c_driver);

MODULE_DESCRIPTION("RT9471 MTK Charger Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
