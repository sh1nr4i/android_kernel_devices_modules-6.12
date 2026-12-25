// SPDX-License-Identifier: GPL-2.0
/*
 * FocalTech FT3681 (FT5662 protocol) I2C Touchscreen Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Reverse-engineered from stock 5.10 ft3681_common.ko and dtbo_a entry0.dts:
 *   - i2c0 @ 0x38, compatible = "focaltech,fts"
 *   - chip_id = 0x5662, rom_id = 0x5662, pb_id = 0x56e2 (ctype 0x008a)
 *   - focaltech,reset-gpio (152), focaltech,avdd-gpio (62),
 *     focaltech,irq-gpio (9), optional focaltech,iovdd-gpio
 *   - focaltech,display-coords = <0 0 0x437f 0x95ff> (16x high-res: 1080x2400)
 *   - focaltech,max-touch-number = 10, focaltech,high-res = 1
 *   - Display notifier via mtk_disp_notifier_register("Touch", &nb)
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/regulator/consumer.h>
#include <linux/power_supply.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/pm_wakeup.h>
#include <linux/jiffies.h>
#include <linux/types.h>
#include <linux/kstrtox.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>

#include "mtk_disp_notify.h"

#define FTS_DRIVER_NAME			"mtk-tpd"
#define FTS_I2C_NAME			"ft3681_ts"
#define FTS_DRIVER_VERSION		"FocalTech FT3681 6.12 (X678B)"

#define FTS_MAX_POINTS_SUPPORT		10
#define FTS_MAX_KEYS			4
#define FTS_ONE_TCH_LEN			6
#define FTS_TOUCH_BUF_LEN		4096
#define FTS_BUS_BUF_LEN			256
#define FTS_I2C_RETRY			3

#define FTS_TOUCH_DOWN			0
#define FTS_TOUCH_UP			1
#define FTS_TOUCH_CONTACT		2
#define FTS_EVENT_DOWN(flag)		((flag) == FTS_TOUCH_DOWN || (flag) == FTS_TOUCH_CONTACT)

/* Registers */
#define FTS_REG_DEVICE_MODE		0x00
#define FTS_REG_GESTURE_STATUS		0x01
#define FTS_REG_POINT_NUM		0x02
#define FTS_REG_CHARGER_MODE_EN		0x8B
#define FTS_REG_EDGE_REJECT		0x8C
#define FTS_REG_BOOT_ID_CMD		0x90
#define FTS_REG_CHIP_ID2		0x9F
#define FTS_REG_CHIP_ID			0xA3
#define FTS_REG_POWER_MODE		0xA5
#define FTS_REG_POWER_MODE_SLEEP	0x03
#define FTS_REG_FW_VER			0xA6
#define FTS_REG_VENDOR_ID		0xA8
#define FTS_REG_GLOVE_MODE_EN		0xC0
#define FTS_REG_COVER_MODE_EN		0xC1
#define FTS_REG_GESTURE_EN		0xD0
#define FTS_REG_GESTURE_OUTPUT_ADDRESS	0xD3

/* FT3681 / FT5662 IDs from stock ft3681_common.ko (.rodata+0xba9c) */
#define FT3681_CHIP_ID			0x5662
#define FT3681_CHIP_IDH			0x56
#define FT3681_CHIP_IDL			0x62
#define FT3681_PB_IDH			0x56
#define FT3681_PB_IDL			0xE2

#define FTS_INFO(fmt, args...) \
	pr_info("[FTS_TS/I]%s: " fmt "\n", __func__, ##args)
#define FTS_ERR(fmt, args...) \
	pr_err("[FTS_TS/E]%s: " fmt "\n", __func__, ##args)
#define FTS_DBG(fmt, args...) \
	pr_debug("[FTS_TS/D]%s: " fmt "\n", __func__, ##args)

struct fts_platform_data {
	int irq_gpio;
	int reset_gpio;
	int avdd_gpio;
	int iovdd_gpio;
	u32 x_min;
	u32 x_max;
	u32 y_min;
	u32 y_max;
	u32 max_touch_number;
	u32 high_res;
	bool have_key;
	u32 key_number;
	u32 keys[FTS_MAX_KEYS];
	u32 key_x_coords[FTS_MAX_KEYS];
	u32 key_y_coords[FTS_MAX_KEYS];
};

struct fts_ic_info {
	u8 chip_idh;
	u8 chip_idl;
	u8 fw_ver;
	u8 vendor_id;
};

struct fts_event {
	int x;
	int y;
	int p;
	int flag;
	int id;
	int area;
};

struct fts_ts_data {
	struct i2c_client *client;
	struct device *dev;
	struct input_dev *input_dev;
	struct fts_platform_data pdata;
	struct fts_ic_info ic_info;

	struct regulator *vdd;
	struct regulator *vcc_i2c;
	bool power_disabled;

	struct mutex bus_lock;
	struct mutex report_mutex;
	spinlock_t irq_lock;

	struct workqueue_struct *ts_workqueue;
	struct work_struct resume_work;
	struct work_struct charger_work;

	struct notifier_block drm_notif;
	struct notifier_block psy_notif;
	bool drm_notif_registered;
	bool psy_notif_registered;

	int irq;
	bool irq_requested;
	bool irq_disabled;
	bool suspended;
	bool glove_mode;
	bool cover_mode;
	bool charger_mode;
	bool gesture_support;
	u8 edge_reject_mode;

	u8 *point_buf;
	int pnt_buf_size;
	int touch_size;
	int touch_point;
	int point_num;
	int touchs;
	int touch_down;
	struct fts_event events[FTS_MAX_POINTS_SUPPORT];

	u8 bus_tx_buf[FTS_BUS_BUF_LEN];
	u8 bus_rx_buf[FTS_BUS_BUF_LEN];
};

static struct fts_ts_data *g_fts_data;

/* ---------------- I2C bus helpers ---------------- */

static int fts_i2c_read(struct fts_ts_data *ts, u8 *cmd, u32 cmdlen,
			u8 *data, u32 datalen)
{
	int ret = 0;
	int i;
	struct i2c_msg msgs[2];
	int msg_num;

	if (!ts || !ts->client || !data || !datalen)
		return -EINVAL;

	mutex_lock(&ts->bus_lock);

	if (cmd && cmdlen > 0) {
		if (cmdlen > FTS_BUS_BUF_LEN) {
			mutex_unlock(&ts->bus_lock);
			return -E2BIG;
		}
		memcpy(ts->bus_tx_buf, cmd, cmdlen);
		msgs[0].addr = ts->client->addr;
		msgs[0].flags = 0;
		msgs[0].len = cmdlen;
		msgs[0].buf = ts->bus_tx_buf;

		msgs[1].addr = ts->client->addr;
		msgs[1].flags = I2C_M_RD;
		msgs[1].len = datalen;
		msgs[1].buf = data;
		msg_num = 2;
	} else {
		msgs[0].addr = ts->client->addr;
		msgs[0].flags = I2C_M_RD;
		msgs[0].len = datalen;
		msgs[0].buf = data;
		msg_num = 1;
	}

	for (i = 0; i < FTS_I2C_RETRY; i++) {
		ret = i2c_transfer(ts->client->adapter, msgs, msg_num);
		if (ret == msg_num) {
			ret = 0;
			break;
		}
		FTS_ERR("i2c_transfer(read) fail, ret=%d (try %d)", ret, i + 1);
		usleep_range(1000, 2000);
	}

	if (ret > 0)
		ret = -EIO;

	mutex_unlock(&ts->bus_lock);
	return ret;
}

static int fts_i2c_write(struct fts_ts_data *ts, u8 *writebuf, u32 writelen)
{
	int ret = 0;
	int i;
	struct i2c_msg msg;

	if (!ts || !ts->client || !writebuf || !writelen)
		return -EINVAL;
	if (writelen > FTS_BUS_BUF_LEN)
		return -E2BIG;

	mutex_lock(&ts->bus_lock);

	memcpy(ts->bus_tx_buf, writebuf, writelen);
	msg.addr = ts->client->addr;
	msg.flags = 0;
	msg.len = writelen;
	msg.buf = ts->bus_tx_buf;

	for (i = 0; i < FTS_I2C_RETRY; i++) {
		ret = i2c_transfer(ts->client->adapter, &msg, 1);
		if (ret == 1) {
			ret = 0;
			break;
		}
		FTS_ERR("i2c_transfer(write) fail, ret=%d (try %d)", ret, i + 1);
		usleep_range(1000, 2000);
	}

	if (ret > 0)
		ret = -EIO;

	mutex_unlock(&ts->bus_lock);
	return ret;
}

static int fts_read_reg(struct fts_ts_data *ts, u8 addr, u8 *val)
{
	return fts_i2c_read(ts, &addr, 1, val, 1);
}

static int fts_write_reg(struct fts_ts_data *ts, u8 addr, u8 val)
{
	u8 buf[2] = { addr, val };

	return fts_i2c_write(ts, buf, sizeof(buf));
}

static int fts_hid2std(struct fts_ts_data *ts)
{
	int ret;
	u8 auc_i2c_write_buf[3] = { 0xEB, 0xAA, 0x09 };
	u8 read_buf[3] = { 0 };

	ret = fts_i2c_write(ts, auc_i2c_write_buf, sizeof(auc_i2c_write_buf));
	if (ret < 0)
		return ret;

	msleep(10);
	ret = fts_i2c_read(ts, NULL, 0, read_buf, sizeof(read_buf));
	if (ret < 0)
		return ret;

	if (read_buf[0] == 0xEB && read_buf[1] == 0xAA && read_buf[2] == 0x08) {
		FTS_INFO("hidi2c change to stdi2c successful");
		return 0;
	}

	return -EIO;
}

/* ---------------- IRQ / Reset / Power ---------------- */

static void fts_irq_disable(struct fts_ts_data *ts)
{
	unsigned long irqflags;

	if (!ts->irq_requested)
		return;

	spin_lock_irqsave(&ts->irq_lock, irqflags);
	if (!ts->irq_disabled) {
		disable_irq_nosync(ts->irq);
		ts->irq_disabled = true;
	}
	spin_unlock_irqrestore(&ts->irq_lock, irqflags);
}

static void fts_irq_enable(struct fts_ts_data *ts)
{
	unsigned long irqflags;

	if (!ts->irq_requested)
		return;

	spin_lock_irqsave(&ts->irq_lock, irqflags);
	if (ts->irq_disabled) {
		enable_irq(ts->irq);
		ts->irq_disabled = false;
	}
	spin_unlock_irqrestore(&ts->irq_lock, irqflags);
}

static int fts_reset_proc(struct fts_ts_data *ts, int hdelayms)
{
	struct gpio_desc *rst;

	if (!gpio_is_valid(ts->pdata.reset_gpio))
		return -EINVAL;

	rst = gpio_to_desc(ts->pdata.reset_gpio);
	if (!rst)
		return -ENODEV;

	gpiod_direction_output_raw(rst, 0);
	msleep(2);
	gpiod_direction_output_raw(rst, 1);
	if (hdelayms > 0)
		msleep(hdelayms);

	return 0;
}

static int fts_power_source_init(struct fts_ts_data *ts)
{
	int ret;

	ts->vdd = regulator_get_optional(ts->dev, "vtouch");
	if (IS_ERR(ts->vdd)) {
		ret = PTR_ERR(ts->vdd);
		ts->vdd = NULL;
		if (ret != -ENODEV)
			FTS_INFO("optional vtouch regulator unavailable (%d)", ret);
	} else if (regulator_count_voltages(ts->vdd) > 0) {
		ret = regulator_set_voltage(ts->vdd, 2800000, 3300000);
		if (ret)
			FTS_ERR("vtouch set_voltage failed ret=%d", ret);
	}

	ts->vcc_i2c = regulator_get_optional(ts->dev, "vcc_i2c");
	if (IS_ERR(ts->vcc_i2c)) {
		ret = PTR_ERR(ts->vcc_i2c);
		ts->vcc_i2c = NULL;
		if (ret != -ENODEV)
			FTS_INFO("optional vcc_i2c regulator unavailable (%d)", ret);
	} else if (regulator_count_voltages(ts->vcc_i2c) > 0) {
		ret = regulator_set_voltage(ts->vcc_i2c, 1800000, 1800000);
		if (ret)
			FTS_ERR("vcc_i2c set_voltage failed ret=%d", ret);
	}

	ts->power_disabled = true;
	return 0;
}

static void fts_power_source_exit(struct fts_ts_data *ts)
{
	if (ts->vcc_i2c) {
		regulator_put(ts->vcc_i2c);
		ts->vcc_i2c = NULL;
	}
	if (ts->vdd) {
		regulator_put(ts->vdd);
		ts->vdd = NULL;
	}
}

static int fts_power_source_ctrl(struct fts_ts_data *ts, bool enable)
{
	struct gpio_desc *desc;
	int ret = 0;

	if (enable) {
		if (!ts->power_disabled)
			return 0;

		if (gpio_is_valid(ts->pdata.reset_gpio)) {
			desc = gpio_to_desc(ts->pdata.reset_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 0);
			msleep(2);
		}

		if (ts->vdd) {
			ret = regulator_enable(ts->vdd);
			if (ret) {
				FTS_ERR("enable vdd regulator failed, ret=%d", ret);
				return ret;
			}
		}

		if (ts->vcc_i2c) {
			ret = regulator_enable(ts->vcc_i2c);
			if (ret) {
				FTS_ERR("enable vcc_i2c regulator failed, ret=%d", ret);
				if (ts->vdd)
					regulator_disable(ts->vdd);
				return ret;
			}
		}

		if (gpio_is_valid(ts->pdata.iovdd_gpio)) {
			desc = gpio_to_desc(ts->pdata.iovdd_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 1);
			msleep(2);
		}

		if (gpio_is_valid(ts->pdata.avdd_gpio)) {
			desc = gpio_to_desc(ts->pdata.avdd_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 1);
			msleep(2);
		}

		ts->power_disabled = false;
	} else {
		if (ts->power_disabled)
			return 0;

		if (gpio_is_valid(ts->pdata.reset_gpio)) {
			desc = gpio_to_desc(ts->pdata.reset_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 0);
			msleep(2);
		}

		if (gpio_is_valid(ts->pdata.avdd_gpio)) {
			desc = gpio_to_desc(ts->pdata.avdd_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 0);
		}

		if (ts->vdd) {
			ret = regulator_disable(ts->vdd);
			if (ret)
				FTS_ERR("disable vdd regulator failed, ret=%d", ret);
		}

		msleep(2);

		if (gpio_is_valid(ts->pdata.iovdd_gpio)) {
			desc = gpio_to_desc(ts->pdata.iovdd_gpio);
			if (desc)
				gpiod_direction_output_raw(desc, 0);
		}

		if (ts->vcc_i2c) {
			ret = regulator_disable(ts->vcc_i2c);
			if (ret)
				FTS_ERR("disable vcc_i2c regulator failed, ret=%d", ret);
		}

		ts->power_disabled = true;
	}

	return ret;
}

static int fts_gpio_configure(struct fts_ts_data *ts)
{
	struct fts_platform_data *pdata = &ts->pdata;
	struct gpio_desc *desc;
	int ret;

	if (gpio_is_valid(pdata->irq_gpio)) {
		ret = gpio_request(pdata->irq_gpio, "fts_irq_gpio");
		if (ret) {
			FTS_ERR("[GPIO] irq gpio %d request failed: %d",
				pdata->irq_gpio, ret);
			return ret;
		}
		desc = gpio_to_desc(pdata->irq_gpio);
		if (!desc || gpiod_direction_input(desc)) {
			FTS_ERR("[GPIO] set_direction for irq gpio failed");
			ret = -EIO;
			goto err_free_irq;
		}
	}

	if (gpio_is_valid(pdata->iovdd_gpio)) {
		ret = gpio_request(pdata->iovdd_gpio, "fts_iovdd_gpio");
		if (ret) {
			FTS_ERR("[GPIO] iovdd gpio %d request failed: %d",
				pdata->iovdd_gpio, ret);
			goto err_free_irq;
		}
		desc = gpio_to_desc(pdata->iovdd_gpio);
		if (!desc || gpiod_direction_output_raw(desc, 1)) {
			FTS_ERR("[GPIO] set_direction for iovdd gpio failed");
			ret = -EIO;
			goto err_free_iovdd;
		}
		msleep(2);
	}

	if (gpio_is_valid(pdata->avdd_gpio)) {
		ret = gpio_request(pdata->avdd_gpio, "fts_avdd_gpio");
		if (ret) {
			FTS_ERR("[GPIO] avdd gpio %d request failed: %d",
				pdata->avdd_gpio, ret);
			goto err_free_iovdd;
		}
		desc = gpio_to_desc(pdata->avdd_gpio);
		if (!desc || gpiod_direction_output_raw(desc, 1)) {
			FTS_ERR("[GPIO] set_direction for avdd gpio failed");
			ret = -EIO;
			goto err_free_avdd;
		}
	}

	if (gpio_is_valid(pdata->reset_gpio)) {
		ret = gpio_request(pdata->reset_gpio, "fts_reset_gpio");
		if (ret) {
			FTS_ERR("[GPIO] reset gpio %d request failed: %d",
				pdata->reset_gpio, ret);
			goto err_free_avdd;
		}
		desc = gpio_to_desc(pdata->reset_gpio);
		if (!desc || gpiod_direction_output_raw(desc, 1)) {
			FTS_ERR("[GPIO] set_direction for reset gpio failed");
			ret = -EIO;
			goto err_free_reset;
		}
	}

	return 0;

err_free_reset:
	if (gpio_is_valid(pdata->reset_gpio))
		gpio_free(pdata->reset_gpio);
err_free_avdd:
	if (gpio_is_valid(pdata->avdd_gpio))
		gpio_free(pdata->avdd_gpio);
err_free_iovdd:
	if (gpio_is_valid(pdata->iovdd_gpio))
		gpio_free(pdata->iovdd_gpio);
err_free_irq:
	if (gpio_is_valid(pdata->irq_gpio))
		gpio_free(pdata->irq_gpio);
	return ret;
}

static void fts_gpio_free(struct fts_ts_data *ts)
{
	struct fts_platform_data *pdata = &ts->pdata;

	if (gpio_is_valid(pdata->reset_gpio))
		gpio_free(pdata->reset_gpio);
	if (gpio_is_valid(pdata->avdd_gpio))
		gpio_free(pdata->avdd_gpio);
	if (gpio_is_valid(pdata->iovdd_gpio))
		gpio_free(pdata->iovdd_gpio);
	if (gpio_is_valid(pdata->irq_gpio))
		gpio_free(pdata->irq_gpio);
}

/* ---------------- Chip identification ---------------- */

static int fts_read_bootid(struct fts_ts_data *ts, u8 *id)
{
	u8 cmd[4] = { 0x55, 0xAA, 0x00, 0x00 };
	u8 id_cmd[4] = { FTS_REG_BOOT_ID_CMD, 0x00, 0x00, 0x00 };
	int ret;

	ret = fts_hid2std(ts);
	if (ret < 0)
		FTS_DBG("hid2std returned %d (continuing)", ret);

	ret = fts_i2c_write(ts, cmd, 1);
	if (ret < 0) {
		FTS_ERR("start cmd 0x55 write fail: %d", ret);
		return ret;
	}

	msleep(10);
	ret = fts_i2c_read(ts, id_cmd, 4, id, 2);
	if (ret < 0) {
		FTS_ERR("read boot id fail: %d", ret);
		return ret;
	}

	FTS_INFO("read boot id: 0x%02x%02x", id[0], id[1]);
	return 0;
}

static bool fts_is_valid_chip_id(u8 idh, u8 idl)
{
	if (idh == FT3681_CHIP_IDH && (idl == FT3681_CHIP_IDL || idl == FT3681_PB_IDL))
		return true;
	/* Also allow other FocalTech 0x56xx / 0x36xx families reported by FW */
	if (idh == 0x56 || idh == 0x36)
		return true;
	return false;
}

static int fts_get_ic_information(struct fts_ts_data *ts)
{
	int ret = 0;
	int cnt = 0;
	u8 chip_id[2] = { 0 };
	u8 id_reg;

	do {
		id_reg = FTS_REG_CHIP_ID;
		ret = fts_read_reg(ts, id_reg, &chip_id[0]);
		if (ret == 0)
			ret = fts_read_reg(ts, FTS_REG_CHIP_ID2, &chip_id[1]);

		if (ret == 0 && fts_is_valid_chip_id(chip_id[0], chip_id[1])) {
			ts->ic_info.chip_idh = chip_id[0];
			ts->ic_info.chip_idl = chip_id[1];
			FTS_INFO("get ic information, chip id = 0x%02x%02x",
				 chip_id[0], chip_id[1]);
			break;
		}

		FTS_INFO("attempt %d: reg read ret=%d id=0x%02x%02x",
			 cnt + 1, ret, chip_id[0], chip_id[1]);
		if (cnt == 1) {
			FTS_INFO("fw may be in boot/hid mode, reading boot id");
			if (fts_read_bootid(ts, chip_id) == 0 &&
			    fts_is_valid_chip_id(chip_id[0], chip_id[1])) {
				ts->ic_info.chip_idh = chip_id[0];
				ts->ic_info.chip_idl = chip_id[1];
				break;
			}
		}

		cnt++;
		msleep(20);
	} while (cnt < 5);

	if (!fts_is_valid_chip_id(ts->ic_info.chip_idh, ts->ic_info.chip_idl)) {
		FTS_ERR("can't get valid FT3681 ic information (last=0x%02x%02x)",
			chip_id[0], chip_id[1]);
		return -ENODEV;
	}

	if (fts_read_reg(ts, FTS_REG_FW_VER, &ts->ic_info.fw_ver) < 0)
		FTS_ERR("read fw_ver failed");
	if (fts_read_reg(ts, FTS_REG_VENDOR_ID, &ts->ic_info.vendor_id) < 0)
		FTS_ERR("read vendor_id failed");

	FTS_INFO("FT3681 ready: chip_id=0x%02x%02x fw_ver=0x%02x vendor_id=0x%02x",
		 ts->ic_info.chip_idh, ts->ic_info.chip_idl,
		 ts->ic_info.fw_ver, ts->ic_info.vendor_id);
	return 0;
}

/* ---------------- DT parsing ---------------- */

static int fts_parse_dt(struct fts_ts_data *ts)
{
	struct device_node *np = ts->dev->of_node;
	struct fts_platform_data *pdata = &ts->pdata;
	u32 coords[4] = { 0 };
	u32 temp_val = 0;
	int ret;

	if (!np)
		return -EINVAL;

	pdata->x_min = 0;
	pdata->y_min = 0;
	pdata->x_max = 1079;
	pdata->y_max = 2399;
	pdata->max_touch_number = FTS_MAX_POINTS_SUPPORT;
	pdata->high_res = 0;
	pdata->irq_gpio = -1;
	pdata->reset_gpio = -1;
	pdata->avdd_gpio = -1;
	pdata->iovdd_gpio = -1;

	ret = of_property_read_u32_array(np, "focaltech,display-coords", coords, 4);
	if (!ret) {
		pdata->x_min = coords[0];
		pdata->y_min = coords[1];
		pdata->x_max = coords[2];
		pdata->y_max = coords[3];
		FTS_INFO("display x(%u %u) y(%u %u)",
			 pdata->x_min, pdata->x_max, pdata->y_min, pdata->y_max);
	}

	if (!of_property_read_u32(np, "focaltech,high-res", &temp_val)) {
		pdata->high_res = temp_val;
		FTS_INFO("high-res = %u", pdata->high_res);
	}

	if (of_property_read_bool(np, "focaltech,have-key")) {
		pdata->have_key = true;
		if (!of_property_read_u32(np, "focaltech,key-number", &pdata->key_number) &&
		    pdata->key_number > 0 && pdata->key_number <= FTS_MAX_KEYS) {
			of_property_read_u32_array(np, "focaltech,keys",
						   pdata->keys, pdata->key_number);
			of_property_read_u32_array(np, "focaltech,key-x-coords",
						   pdata->key_x_coords, pdata->key_number);
			of_property_read_u32_array(np, "focaltech,key-y-coords",
						   pdata->key_y_coords, pdata->key_number);
		}
	}

	pdata->reset_gpio = of_get_named_gpio(np, "focaltech,reset-gpio", 0);
	pdata->irq_gpio = of_get_named_gpio(np, "focaltech,irq-gpio", 0);
	pdata->iovdd_gpio = of_get_named_gpio(np, "focaltech,iovdd-gpio", 0);
	pdata->avdd_gpio = of_get_named_gpio(np, "focaltech,avdd-gpio", 0);

	if (!of_property_read_u32(np, "focaltech,max-touch-number", &temp_val)) {
		if (temp_val < 2)
			temp_val = 2;
		else if (temp_val > FTS_MAX_POINTS_SUPPORT)
			temp_val = FTS_MAX_POINTS_SUPPORT;
		pdata->max_touch_number = temp_val;
	} else {
		FTS_INFO("max-touch-number not set, defaulting to %u",
			 pdata->max_touch_number);
	}

	FTS_INFO("max touch number:%u, irq gpio:%d, reset gpio:%d, iovdd gpio:%d, avdd gpio:%d",
		 pdata->max_touch_number, pdata->irq_gpio, pdata->reset_gpio,
		 pdata->iovdd_gpio, pdata->avdd_gpio);
	return 0;
}

/* ---------------- Input reporting & IRQ handler ---------------- */

static void fts_release_all_finger(struct fts_ts_data *ts)
{
	int i;

	mutex_lock(&ts->report_mutex);
	for (i = 0; i < (int)ts->pdata.max_touch_number; i++) {
		input_mt_slot(ts->input_dev, i);
		input_mt_report_slot_state(ts->input_dev, MT_TOOL_FINGER, false);
	}
	input_report_key(ts->input_dev, BTN_TOUCH, 0);
	input_sync(ts->input_dev);
	ts->touchs = 0;
	ts->touch_down = 0;
	mutex_unlock(&ts->report_mutex);
}

static void fts_input_report_b(struct fts_ts_data *ts)
{
	int i;
	int touch_count = 0;
	int up_point = 0;
	bool va_reported = false;
	u32 max_touch = ts->pdata.max_touch_number;

	mutex_lock(&ts->report_mutex);

	for (i = 0; i < ts->touch_point; i++) {
		struct fts_event *ev = &ts->events[i];

		if (ev->id < 0 || ev->id >= (int)max_touch)
			continue;

		if (FTS_EVENT_DOWN(ev->flag)) {
			input_mt_slot(ts->input_dev, ev->id);
			input_mt_report_slot_state(ts->input_dev, MT_TOOL_FINGER, true);
			input_report_abs(ts->input_dev, ABS_MT_PRESSURE, ev->p);
			input_report_abs(ts->input_dev, ABS_MT_TOUCH_MAJOR, ev->area);
			input_report_abs(ts->input_dev, ABS_MT_POSITION_X, ev->x);
			input_report_abs(ts->input_dev, ABS_MT_POSITION_Y, ev->y);
			ts->touchs |= BIT(ev->id);
			touch_count++;
			va_reported = true;
		} else {
			input_mt_slot(ts->input_dev, ev->id);
			input_mt_report_slot_state(ts->input_dev, MT_TOOL_FINGER, false);
			ts->touchs &= ~BIT(ev->id);
			up_point++;
		}
	}

	if (unlikely(ts->point_num == 0 && ts->touchs)) {
		for (i = 0; i < (int)max_touch; i++) {
			if (ts->touchs & BIT(i)) {
				input_mt_slot(ts->input_dev, i);
				input_mt_report_slot_state(ts->input_dev, MT_TOOL_FINGER, false);
			}
		}
		ts->touchs = 0;
		up_point = 1;
	}

	if (va_reported) {
		if (!ts->touch_down) {
			input_report_key(ts->input_dev, BTN_TOUCH, 1);
			ts->touch_down = 1;
		}
	} else if (up_point && !ts->touchs) {
		input_report_key(ts->input_dev, BTN_TOUCH, 0);
		ts->touch_down = 0;
	}

	input_sync(ts->input_dev);
	mutex_unlock(&ts->report_mutex);
}

static DEFINE_MUTEX(fts_gesture_proc_lock);
static struct proc_dir_entry *fts_proc_gesture_func;
static struct proc_dir_entry *fts_proc_gesture_state;
static u8 fts_gesturedouble_en;
static u8 fts_gesturechar_en;
static u8 fts_gesturemusic_en;
static u8 fts_gestureclick_en;
static u8 fts_gestures_flag[32];
static int fts_gesture_enabled;
static u8 fts_last_gesture_code;

static void fts_gesture_sync_enable(void)
{
	fts_gesture_enabled =
		((fts_gesturechar_en | fts_gesturedouble_en) & 1) |
		(fts_gesturemusic_en & 1) | (fts_gestureclick_en & 1);
	if (g_fts_data)
		g_fts_data->gesture_support = (fts_gesture_enabled != 0);
}

static u8 fts_gesture_id_translate(u8 raw_id)
{
	/* Exact stock X678B ft3681_common.ko GestureIdTranslate (.rodata+0xb1d0) */
	switch (raw_id) {
	case 0x20: return 0xbb; /* left */
	case 0x21: return 0xaa; /* right */
	case 0x22: return 0xba; /* up */
	case 0x23: return 0xab; /* down */
	case 0x24: return 0xcc; /* double tap */
	case 0x25: return 0xbe; /* single tap */
	case 0x30: return 0x6f; /* 'o' */
	case 0x31: return 0x77; /* 'w' */
	case 0x32: return 0x6d; /* 'm' */
	case 0x33: return 0x65; /* 'e' */
	case 0x34: return 0x63; /* 'c' */
	case 0x46: return 0x73; /* 's' */
	case 0x54: return 0x76; /* 'v' */
	case 0x65: return 0x7a; /* 'z' */
	default:   return 0xff;
	}
}

static ssize_t fts_gesture_func_read(struct file *file, char __user *buf,
				     size_t count, loff_t *ppos)
{
	char out[8];
	int len;

	if (*ppos > 0)
		return 0;
	mutex_lock(&fts_gesture_proc_lock);
	len = scnprintf(out, sizeof(out), "%c\n",
			fts_last_gesture_code == 0xcc ? 'f' :
			(fts_last_gesture_code ? fts_last_gesture_code : 0));
	mutex_unlock(&fts_gesture_proc_lock);
	if (len > count)
		len = count;
	if (copy_to_user(buf, out, len))
		return -EFAULT;
	*ppos += len;
	return len;
}

static ssize_t fts_gesture_func_write(struct file *file, const char __user *buf,
				      size_t count, loff_t *ppos)
{
	char cmd[4] = { '0', '0', '0', '\0' };
	size_t n = min_t(size_t, count, 3);
	unsigned long val;

	if (n < 3)
		return count;
	if (copy_from_user(cmd, buf, 3))
		return -EFAULT;

	mutex_lock(&fts_gesture_proc_lock);
	if (cmd[1] == 'l') {
		if (cmd[2] == '1')
			fts_gesturechar_en = 1;
		else if (cmd[2] == '2')
			fts_gesturechar_en = 0;
	} else if (cmd[1] == 'p') {
		if (cmd[2] == '1')
			fts_gestureclick_en = 1;
		else if (cmd[2] == '2')
			fts_gestureclick_en = 0;
	} else if (cmd[1] == '0' &&
		   cmd[0] >= 'A' && cmd[0] <= 'z' &&
		   (cmd[2] == '1' || cmd[2] == '2')) {
		val = (unsigned char)cmd[0];
		if (cmd[2] == '1')
			fts_gestures_flag[val >> 3] |= BIT(val & 7);
		else
			fts_gestures_flag[val >> 3] &= ~BIT(val & 7);
	} else if (cmd[1] >= 'a' && cmd[1] <= 'c' &&
		   cmd[0] >= 'A' && cmd[0] <= 'z' &&
		   (cmd[2] == '1' || cmd[2] == '2')) {
		char hexbuf[3] = { cmd[0], cmd[1], '\0' };

		if (kstrtoul(hexbuf, 16, &val) == 0 && val < 256) {
			if (cmd[2] == '1') {
				if (val == 0xcc)
					fts_gesturedouble_en = 1;
				else if (val == 0xaa || val == 0xab ||
					 val == 0xba || val == 0xbb)
					fts_gesturemusic_en = 1;
				fts_gestures_flag[val >> 3] |= BIT(val & 7);
			} else {
				if (val == 0xcc)
					fts_gesturedouble_en = 0;
				else if (val == 0xaa || val == 0xab ||
					 val == 0xba || val == 0xbb)
					fts_gesturemusic_en = 0;
				fts_gestures_flag[val >> 3] &= ~BIT(val & 7);
			}
		}
	}
	fts_gesture_sync_enable();
	mutex_unlock(&fts_gesture_proc_lock);

	FTS_INFO("gesture_function cmd=%.3s dbl=%u char=%u music=%u click=%u en=%d",
		 cmd, fts_gesturedouble_en, fts_gesturechar_en,
		 fts_gesturemusic_en, fts_gestureclick_en, fts_gesture_enabled);
	return count;
}

static const struct proc_ops fts_gesture_func_ops = {
	.proc_read = fts_gesture_func_read,
	.proc_write = fts_gesture_func_write,
};

static ssize_t fts_gesture_state_read(struct file *file, char __user *buf,
				      size_t count, loff_t *ppos)
{
	char out[128];
	int len;

	if (*ppos > 0)
		return 0;
	mutex_lock(&fts_gesture_proc_lock);
	len = scnprintf(out, sizeof(out),
			"cc : %u\nal : %u\nmusic : %u\nclick : %u\nen : %d\n",
			fts_gesturedouble_en, fts_gesturechar_en,
			fts_gesturemusic_en, fts_gestureclick_en,
			fts_gesture_enabled);
	mutex_unlock(&fts_gesture_proc_lock);
	if (len > count)
		len = count;
	if (copy_to_user(buf, out, len))
		return -EFAULT;
	*ppos += len;
	return len;
}

static const struct proc_ops fts_gesture_state_ops = {
	.proc_read = fts_gesture_state_read,
};

static void fts_gesture_proc_init(void)
{
	if (!fts_proc_gesture_func)
		fts_proc_gesture_func = proc_create("gesture_function", 0666,
						    NULL, &fts_gesture_func_ops);
	if (!fts_proc_gesture_state)
		fts_proc_gesture_state = proc_create("gesture_state", 0666,
						     NULL, &fts_gesture_state_ops);
	FTS_INFO("gesture proc init func=%d state=%d",
		 !!fts_proc_gesture_func, !!fts_proc_gesture_state);
}

static void fts_gesture_proc_deinit(void)
{
	if (fts_proc_gesture_state) {
		proc_remove(fts_proc_gesture_state);
		fts_proc_gesture_state = NULL;
	}
	if (fts_proc_gesture_func) {
		proc_remove(fts_proc_gesture_func);
		fts_proc_gesture_func = NULL;
	}
}

static void fts_gesture_readdata(struct fts_ts_data *ts)
{
	u8 cmd = FTS_REG_GESTURE_OUTPUT_ADDRESS;
	u8 buf[26] = { 0 };
	u8 code;

	if (fts_i2c_read(ts, &cmd, 1, buf, sizeof(buf)) < 0)
		return;

	code = fts_gesture_id_translate(buf[0]);
	FTS_INFO("gesture raw=0x%02x point_num=%u code=0x%02x",
		 buf[0], buf[1], code);
	if (code == 0xbe && fts_gestureclick_en) {
		input_report_key(ts->input_dev, KEY_F20, 1);
		input_sync(ts->input_dev);
		input_report_key(ts->input_dev, KEY_F20, 0);
		input_sync(ts->input_dev);
		return;
	}
	if (code != 0xff &&
	    (fts_gestures_flag[code >> 3] & BIT(code & 7)) &&
	    (!(code >= 'a' && code <= 'z') || fts_gesturechar_en)) {
		fts_last_gesture_code = code;
		/* Matches stock GestureHandle + mtk-tpd.kl: key 183 WAKEUP */
		input_report_key(ts->input_dev, KEY_F13, 1);
		input_sync(ts->input_dev);
		input_report_key(ts->input_dev, KEY_F13, 0);
		input_sync(ts->input_dev);
	}
}

static int fts_read_touchdata(struct fts_ts_data *ts)
{
	u8 cmd = FTS_REG_GESTURE_STATUS; /* 0x01 */
	u8 *buf = ts->point_buf;
	u32 max_touch = ts->pdata.max_touch_number;
	int ret, i;
	int event_type;

	memset(buf, 0xFF, ts->pnt_buf_size);
	ts->point_num = 0;
	ts->touch_point = 0;

	/*
	 * Matches stock ft3681_common.ko fts_irq_handler (0x4c70..0x4ebc):
	 * read starts at register 0x01:
	 *   buf[0] = reg 0x01 (gesture / event)
	 *   buf[1] = reg 0x02 (high nibble event type, low nibble point_num)
	 *   buf[2 + i*6 .. 7 + i*6] = touch slot i
	 */
	ret = fts_i2c_read(ts, &cmd, 1, buf, ts->pnt_buf_size);
	if (ret < 0) {
		FTS_ERR("read touchdata failed: %d", ret);
		return ret;
	}

	if (ts->suspended && ts->gesture_support) {
		u8 gest_en = 0;

		if (fts_read_reg(ts, FTS_REG_GESTURE_EN, &gest_en) == 0 && gest_en == 1) {
			fts_gesture_readdata(ts);
			return 1;
		}
	}

	event_type = buf[1] >> 4;
	if (event_type != 0 && event_type != 2 && event_type != 8)
		return 1;

	ts->point_num = buf[1] & 0x0F;
	if (ts->point_num > (int)max_touch) {
		FTS_ERR("invalid point_num(%d)", ts->point_num);
		return -EINVAL;
	}

	for (i = 0; i < (int)max_touch; i++) {
		int base = 2 + i * FTS_ONE_TCH_LEN;
		u8 id_byte = buf[base + 2];
		int id;
		int flag;
		int x, y, area;

		if (id_byte > 0x9F)
			break;

		id = id_byte >> 4;
		if (id >= (int)max_touch) {
			FTS_ERR("ID(%d) beyond max_touch_number(%u)", id, max_touch);
			return -EINVAL;
		}

		flag = buf[base] >> 6;
		if (ts->pdata.high_res) {
			/* Exact 16-bit high-res decoding from stock ft3681_common.ko */
			x = ((buf[base] & 0x0F) << 12) |
			    (buf[base + 1] << 4) |
			    ((buf[base + 4] >> 4) & 0x0F);
			y = ((buf[base + 2] & 0x0F) << 12) |
			    (buf[base + 3] << 4) |
			    (buf[base + 4] & 0x0F);
		} else {
			x = ((buf[base] & 0x0F) << 8) | buf[base + 1];
			y = ((buf[base + 2] & 0x0F) << 8) | buf[base + 3];
		}

		area = buf[base + 5] ? buf[base + 5] : 9;

		ts->events[ts->touch_point].id = id;
		ts->events[ts->touch_point].flag = flag;
		ts->events[ts->touch_point].x = x;
		ts->events[ts->touch_point].y = y;
		ts->events[ts->touch_point].p = 0x3F;
		ts->events[ts->touch_point].area = area;
		ts->touch_point++;

		if (FTS_EVENT_DOWN(flag) && ts->point_num == 0) {
			FTS_ERR("abnormal touch data: down event with point_num=0");
			return -EINVAL;
		}
	}

	if (ts->touch_point == 0 && ts->point_num == 0)
		return 0;

	return 0;
}

static irqreturn_t fts_irq_handler(int irq, void *data)
{
	struct fts_ts_data *ts = data;
	int ret;

	if (ts->suspended && ts->gesture_support)
		pm_wakeup_dev_event(ts->dev, 2000, false);

	ret = fts_read_touchdata(ts);
	if (ret == 0)
		fts_input_report_b(ts);

	return IRQ_HANDLED;
}

/* ---------------- Mode helpers & Suspend / Resume ---------------- */

static void fts_mode_recovery(struct fts_ts_data *ts)
{
	if (ts->glove_mode)
		fts_write_reg(ts, FTS_REG_GLOVE_MODE_EN, 1);
	if (ts->cover_mode)
		fts_write_reg(ts, FTS_REG_COVER_MODE_EN, 1);
	if (ts->charger_mode)
		fts_write_reg(ts, FTS_REG_CHARGER_MODE_EN, 1);
	if (ts->edge_reject_mode)
		fts_write_reg(ts, FTS_REG_EDGE_REJECT, ts->edge_reject_mode);
}

static int fts_ts_suspend(struct fts_ts_data *ts)
{
	if (ts->suspended)
		return 0;

	FTS_INFO("suspend enter (gesture=%d)", ts->gesture_support);
	if (ts->gesture_support) {
		u8 state = 0;
		int i;

		if (ts->irq_requested)
			enable_irq_wake(ts->irq);
		for (i = 0; i < 5; i++) {
			fts_write_reg(ts, 0xD1, 0xFF);
			fts_write_reg(ts, 0xD2, 0xFF);
			fts_write_reg(ts, 0xD5, 0xFF);
			fts_write_reg(ts, 0xD6, 0xFF);
			fts_write_reg(ts, 0xD7, 0xFF);
			fts_write_reg(ts, 0xD8, 0xFF);
			fts_write_reg(ts, FTS_REG_GESTURE_EN, 1);
			msleep(1);
			if (fts_read_reg(ts, FTS_REG_GESTURE_EN, &state) == 0 &&
			    state == 1)
				break;
		}
		FTS_INFO("gesture suspend state=%u (tries=%d)", state, i);
	} else {
		fts_irq_disable(ts);
		fts_write_reg(ts, FTS_REG_POWER_MODE, FTS_REG_POWER_MODE_SLEEP);
	}

	fts_release_all_finger(ts);
	ts->suspended = true;
	return 0;
}

static int fts_ts_resume(struct fts_ts_data *ts)
{
	if (!ts->suspended)
		return 0;

	FTS_INFO("resume enter");
	fts_release_all_finger(ts);

	if (ts->gesture_support) {
		u8 state = 0xFF;
		int i;

		if (ts->irq_requested)
			disable_irq_wake(ts->irq);
		for (i = 0; i < 5; i++) {
			fts_write_reg(ts, FTS_REG_GESTURE_EN, 0);
			msleep(1);
			if (fts_read_reg(ts, FTS_REG_GESTURE_EN, &state) == 0 &&
			    state == 0)
				break;
		}
		FTS_INFO("gesture resume state=%u (tries=%d)", state, i);
	} else {
		fts_reset_proc(ts, 200);
		fts_irq_enable(ts);
	}

	fts_mode_recovery(ts);
	ts->suspended = false;
	return 0;
}

static void fts_resume_work(struct work_struct *work)
{
	struct fts_ts_data *ts = container_of(work, struct fts_ts_data, resume_work);

	fts_ts_resume(ts);
}

static void fts_charger_work(struct work_struct *work)
{
	struct fts_ts_data *ts = container_of(work, struct fts_ts_data, charger_work);
	struct power_supply *psy;
	union power_supply_propval val = { 0 };
	bool online = false;

	psy = power_supply_get_by_name("usb");
	if (psy) {
		if (power_supply_get_property(psy, POWER_SUPPLY_PROP_ONLINE, &val) == 0)
			online = !!val.intval;
		power_supply_put(psy);
	}

	if (!online) {
		psy = power_supply_get_by_name("ac");
		if (psy) {
			if (power_supply_get_property(psy, POWER_SUPPLY_PROP_ONLINE, &val) == 0)
				online = !!val.intval;
			power_supply_put(psy);
		}
	}

	if (ts->charger_mode != online) {
		ts->charger_mode = online;
		if (!ts->suspended)
			fts_write_reg(ts, FTS_REG_CHARGER_MODE_EN, online ? 1 : 0);
	}
}

static int fts_drm_notifier_callback(struct notifier_block *nb,
				     unsigned long event, void *data)
{
	struct fts_ts_data *ts = container_of(nb, struct fts_ts_data, drm_notif);
	int *blank = data;

	if (!blank)
		return 0;

	if (event == MTK_DISP_EARLY_EVENT_BLANK && *blank == MTK_DISP_BLANK_POWERDOWN) {
		cancel_work_sync(&ts->resume_work);
		fts_ts_suspend(ts);
	} else if (event == MTK_DISP_EVENT_BLANK && *blank == MTK_DISP_BLANK_UNBLANK) {
		queue_work(ts->ts_workqueue, &ts->resume_work);
	}

	return 0;
}

static int fts_psy_notifier_callback(struct notifier_block *nb,
				     unsigned long event, void *data)
{
	struct fts_ts_data *ts = container_of(nb, struct fts_ts_data, psy_notif);

	if (event == PSY_EVENT_PROP_CHANGED && ts->ts_workqueue)
		queue_work(ts->ts_workqueue, &ts->charger_work);

	return NOTIFY_OK;
}

/* ---------------- Sysfs attributes ---------------- */

static ssize_t fts_fw_version_show(struct device *dev,
				   struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	u8 fw_ver = 0;

	if (fts_read_reg(ts, FTS_REG_FW_VER, &fw_ver) == 0)
		ts->ic_info.fw_ver = fw_ver;
	return sysfs_emit(buf, "0x%02x\n", ts->ic_info.fw_ver);
}
static DEVICE_ATTR_RO(fts_fw_version);

static ssize_t fts_chip_id_show(struct device *dev,
				struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "0x%02x%02x\n",
			  ts->ic_info.chip_idh, ts->ic_info.chip_idl);
}
static DEVICE_ATTR_RO(fts_chip_id);

static ssize_t fts_hw_reset_store(struct device *dev,
				  struct device_attribute *attr,
				  const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	fts_irq_disable(ts);
	fts_reset_proc(ts, 200);
	fts_mode_recovery(ts);
	fts_irq_enable(ts);
	return count;
}
static DEVICE_ATTR_WO(fts_hw_reset);

static ssize_t fts_irq_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d (disabled=%d)\n", ts->irq, ts->irq_disabled);
}

static ssize_t fts_irq_store(struct device *dev,
			     struct device_attribute *attr,
			     const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	if (en)
		fts_irq_enable(ts);
	else
		fts_irq_disable(ts);
	return count;
}
static DEVICE_ATTR_RW(fts_irq);

static ssize_t fts_glove_mode_show(struct device *dev,
				   struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", ts->glove_mode);
}

static ssize_t fts_glove_mode_store(struct device *dev,
				    struct device_attribute *attr,
				    const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	ts->glove_mode = en;
	fts_write_reg(ts, FTS_REG_GLOVE_MODE_EN, en ? 1 : 0);
	return count;
}
static DEVICE_ATTR_RW(fts_glove_mode);

static ssize_t fts_cover_mode_show(struct device *dev,
				   struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", ts->cover_mode);
}

static ssize_t fts_cover_mode_store(struct device *dev,
				    struct device_attribute *attr,
				    const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	ts->cover_mode = en;
	fts_write_reg(ts, FTS_REG_COVER_MODE_EN, en ? 1 : 0);
	return count;
}
static DEVICE_ATTR_RW(fts_cover_mode);

static ssize_t fts_charger_mode_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", ts->charger_mode);
}

static ssize_t fts_charger_mode_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	ts->charger_mode = en;
	fts_write_reg(ts, FTS_REG_CHARGER_MODE_EN, en ? 1 : 0);
	return count;
}
static DEVICE_ATTR_RW(fts_charger_mode);

static ssize_t fts_gesture_mode_show(struct device *dev,
				     struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%d\n", ts->gesture_support);
}

static ssize_t fts_gesture_mode_store(struct device *dev,
				      struct device_attribute *attr,
				      const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	bool en;

	if (kstrtobool(buf, &en))
		return -EINVAL;
	ts->gesture_support = en;
	return count;
}
static DEVICE_ATTR_RW(fts_gesture_mode);

static ssize_t fts_edge_reject_show(struct device *dev,
				    struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);

	return sysfs_emit(buf, "%u\n", ts->edge_reject_mode);
}

static ssize_t fts_edge_reject_store(struct device *dev,
				     struct device_attribute *attr,
				     const char *buf, size_t count)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	u8 mode;

	if (kstrtou8(buf, 0, &mode))
		return -EINVAL;
	ts->edge_reject_mode = mode;
	fts_write_reg(ts, FTS_REG_EDGE_REJECT, mode);
	return count;
}
static DEVICE_ATTR_RW(fts_edge_reject);

static ssize_t fts_dump_reg_show(struct device *dev,
				 struct device_attribute *attr, char *buf)
{
	struct fts_ts_data *ts = dev_get_drvdata(dev);
	static const u8 regs[] = {
		FTS_REG_DEVICE_MODE, FTS_REG_POINT_NUM, FTS_REG_CHARGER_MODE_EN,
		FTS_REG_EDGE_REJECT, FTS_REG_CHIP_ID2, FTS_REG_CHIP_ID,
		FTS_REG_POWER_MODE, FTS_REG_FW_VER, FTS_REG_VENDOR_ID,
		FTS_REG_GLOVE_MODE_EN, FTS_REG_COVER_MODE_EN, FTS_REG_GESTURE_EN
	};
	int len = 0;
	int i;

	for (i = 0; i < ARRAY_SIZE(regs); i++) {
		u8 val = 0;
		int ret = fts_read_reg(ts, regs[i], &val);

		if (ret == 0)
			len += sysfs_emit_at(buf, len, "0x%02x = 0x%02x\n", regs[i], val);
		else
			len += sysfs_emit_at(buf, len, "0x%02x = ERR(%d)\n", regs[i], ret);
	}
	return len;
}
static DEVICE_ATTR_RO(fts_dump_reg);

static struct attribute *fts_attrs[] = {
	&dev_attr_fts_fw_version.attr,
	&dev_attr_fts_chip_id.attr,
	&dev_attr_fts_hw_reset.attr,
	&dev_attr_fts_irq.attr,
	&dev_attr_fts_glove_mode.attr,
	&dev_attr_fts_cover_mode.attr,
	&dev_attr_fts_charger_mode.attr,
	&dev_attr_fts_gesture_mode.attr,
	&dev_attr_fts_edge_reject.attr,
	&dev_attr_fts_dump_reg.attr,
	NULL,
};

static const struct attribute_group fts_attr_group = {
	.attrs = fts_attrs,
};

/* ---------------- Input device setup ---------------- */

static int fts_input_init(struct fts_ts_data *ts)
{
	struct fts_platform_data *pdata = &ts->pdata;
	struct input_dev *input_dev;
	int ret;
	int i;

	input_dev = input_allocate_device();
	if (!input_dev) {
		FTS_ERR("Failed to allocate input device");
		return -ENOMEM;
	}

	input_dev->name = FTS_DRIVER_NAME;
	input_dev->id.bustype = BUS_I2C;
	input_dev->dev.parent = ts->dev;
	input_set_drvdata(input_dev, ts);

	__set_bit(EV_SYN, input_dev->evbit);
	__set_bit(EV_ABS, input_dev->evbit);
	__set_bit(EV_KEY, input_dev->evbit);
	__set_bit(BTN_TOUCH, input_dev->keybit);
	__set_bit(INPUT_PROP_DIRECT, input_dev->propbit);
	input_set_capability(input_dev, EV_KEY, KEY_POWER);
	input_set_capability(input_dev, EV_KEY, KEY_F13); /* 183 = 0xb7 WAKEUP */
	input_set_capability(input_dev, EV_KEY, KEY_F20); /* 190 = 0xbe single tap */

	if (pdata->have_key) {
		for (i = 0; i < (int)pdata->key_number; i++)
			input_set_capability(input_dev, EV_KEY, pdata->keys[i]);
	}

	ret = input_mt_init_slots(input_dev, pdata->max_touch_number, INPUT_MT_DIRECT);
	if (ret) {
		FTS_ERR("input_mt_init_slots failed: %d", ret);
		input_free_device(input_dev);
		return ret;
	}

	input_set_abs_params(input_dev, ABS_MT_POSITION_X,
			     pdata->x_min, pdata->x_max, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_POSITION_Y,
			     pdata->y_min, pdata->y_max, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_TOUCH_MAJOR, 0, 255, 0, 0);
	input_set_abs_params(input_dev, ABS_MT_PRESSURE, 0, 255, 0, 0);

	ret = input_register_device(input_dev);
	if (ret) {
		FTS_ERR("Input device registration failed: %d", ret);
		input_free_device(input_dev);
		return ret;
	}

	ts->input_dev = input_dev;
	return 0;
}

/* ---------------- Probe / Remove ---------------- */

static int fts_ts_probe(struct i2c_client *client)
{
	struct fts_ts_data *ts;
	int ret;

	FTS_INFO("%s probe start (addr=0x%02x)", FTS_DRIVER_VERSION, client->addr);

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C)) {
		FTS_ERR("I2C_FUNC_I2C not supported");
		return -ENODEV;
	}

	ts = kzalloc(sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;

	ts->client = client;
	ts->dev = &client->dev;
	mutex_init(&ts->bus_lock);
	mutex_init(&ts->report_mutex);
	spin_lock_init(&ts->irq_lock);
	i2c_set_clientdata(client, ts);
	g_fts_data = ts;

	ret = fts_parse_dt(ts);
	if (ret)
		goto err_free_ts;

	ts->ts_workqueue = alloc_workqueue("fts_wq", WQ_MEM_RECLAIM | WQ_HIGHPRI, 1);
	if (!ts->ts_workqueue) {
		FTS_ERR("create fts workqueue fail");
		ret = -ENOMEM;
		goto err_free_ts;
	}
	INIT_WORK(&ts->resume_work, fts_resume_work);
	INIT_WORK(&ts->charger_work, fts_charger_work);

	ts->pnt_buf_size = 2 + ts->pdata.max_touch_number * FTS_ONE_TCH_LEN;
	ts->point_buf = kzalloc(FTS_TOUCH_BUF_LEN, GFP_KERNEL);
	if (!ts->point_buf) {
		ret = -ENOMEM;
		goto err_destroy_wq;
	}

	ret = fts_gpio_configure(ts);
	if (ret)
		goto err_free_buf;

	fts_power_source_init(ts);
	ret = fts_power_source_ctrl(ts, true);
	if (ret)
		goto err_power_exit;

	/* Reset FT3681 and wait for firmware startup */
	fts_reset_proc(ts, 200);

	ret = fts_get_ic_information(ts);
	if (ret) {
		FTS_ERR("not focal IC or I2C no response, aborting probe");
		goto err_power_off;
	}

	ret = fts_input_init(ts);
	if (ret)
		goto err_power_off;

	ret = sysfs_create_group(&ts->dev->kobj, &fts_attr_group);
	if (ret)
		FTS_ERR("sysfs_create_group failed: %d", ret);

	if (gpio_is_valid(ts->pdata.irq_gpio))
		ts->irq = gpiod_to_irq(gpio_to_desc(ts->pdata.irq_gpio));
	if (ts->irq <= 0)
		ts->irq = client->irq;

	if (ts->irq > 0) {
		ret = request_threaded_irq(ts->irq, NULL, fts_irq_handler,
					   IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
					   FTS_I2C_NAME, ts);
		if (ret) {
			FTS_ERR("request_threaded_irq(%d) failed: %d", ts->irq, ret);
			goto err_rm_sysfs;
		}
		ts->irq_requested = true;
		FTS_INFO("registered threaded IRQ %d", ts->irq);
	} else {
		FTS_ERR("invalid IRQ %d", ts->irq);
		ret = -EINVAL;
		goto err_rm_sysfs;
	}

	ts->drm_notif.notifier_call = fts_drm_notifier_callback;
	ret = mtk_disp_notifier_register("Touch", &ts->drm_notif);
	if (ret)
		FTS_ERR("mtk_disp_notifier_register failed: %d", ret);
	else
		ts->drm_notif_registered = true;

	ts->psy_notif.notifier_call = fts_psy_notifier_callback;
	ret = power_supply_reg_notifier(&ts->psy_notif);
	if (ret)
		FTS_ERR("power_supply_reg_notifier failed: %d", ret);
	else
		ts->psy_notif_registered = true;

	device_init_wakeup(ts->dev, true);
	fts_gesture_proc_init();
	FTS_INFO("Touch Screen(I2C BUS) driver probe successfully (coords %u..%u x %u..%u, high_res=%u)",
		 ts->pdata.x_min, ts->pdata.x_max,
		 ts->pdata.y_min, ts->pdata.y_max, ts->pdata.high_res);
	return 0;

err_rm_sysfs:
	sysfs_remove_group(&ts->dev->kobj, &fts_attr_group);
	input_unregister_device(ts->input_dev);
err_power_off:
	fts_power_source_ctrl(ts, false);
err_power_exit:
	fts_power_source_exit(ts);
	fts_gpio_free(ts);
err_free_buf:
	kfree(ts->point_buf);
err_destroy_wq:
	destroy_workqueue(ts->ts_workqueue);
err_free_ts:
	i2c_set_clientdata(client, NULL);
	g_fts_data = NULL;
	kfree(ts);
	return ret;
}

static void fts_ts_remove(struct i2c_client *client)
{
	struct fts_ts_data *ts = i2c_get_clientdata(client);

	if (!ts)
		return;

	fts_gesture_proc_deinit();
	device_init_wakeup(ts->dev, false);

	if (ts->psy_notif_registered)
		power_supply_unreg_notifier(&ts->psy_notif);

	if (ts->drm_notif_registered)
		mtk_disp_notifier_unregister(&ts->drm_notif);

	cancel_work_sync(&ts->resume_work);
	cancel_work_sync(&ts->charger_work);

	if (ts->irq_requested) {
		free_irq(ts->irq, ts);
		ts->irq_requested = false;
	}

	sysfs_remove_group(&ts->dev->kobj, &fts_attr_group);

	if (ts->input_dev)
		input_unregister_device(ts->input_dev);

	fts_power_source_ctrl(ts, false);
	fts_power_source_exit(ts);
	fts_gpio_free(ts);

	if (ts->ts_workqueue)
		destroy_workqueue(ts->ts_workqueue);

	kfree(ts->point_buf);
	i2c_set_clientdata(client, NULL);
	g_fts_data = NULL;
	kfree(ts);
}

static const struct i2c_device_id fts_ts_id[] = {
	{ FTS_I2C_NAME, 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, fts_ts_id);

static const struct of_device_id fts_dt_match[] = {
	{ .compatible = "focaltech,fts" },
	{ }
};
MODULE_DEVICE_TABLE(of, fts_dt_match);

static struct i2c_driver fts_ts_i2c_driver = {
	.probe = fts_ts_probe,
	.remove = fts_ts_remove,
	.id_table = fts_ts_id,
	.driver = {
		.name = FTS_DRIVER_NAME,
		.owner = THIS_MODULE,
		.of_match_table = fts_dt_match,
	},
};

module_i2c_driver(fts_ts_i2c_driver);

MODULE_AUTHOR("FocalTech Driver Team");
MODULE_DESCRIPTION("FocalTech FT3681 I2C Touchscreen Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
