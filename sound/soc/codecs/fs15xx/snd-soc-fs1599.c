// SPDX-License-Identifier: GPL-2.0
/*
 * FourSemi FS1599 / FS15XX Smart PA I2C Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Matches stock 5.10 snd-soc-fs1599.ko behavior:
 *   - i2c3 @ 0x34 and 0x35, compatible = "foursemi,fs15xx"
 *   - 16-bit big-endian I2C register access
 *   - DEVID register 0x02 (fallback log 0x03), status 0x0e (0x0003 = ready)
 *   - Lazy loads /vendor/firmware/fs1599.fsm preset tables (COMMON + SCENE)
 *   - Registers with mtk_spk_register_ext_pa() so Ext_Speaker_Amp powers on PAs
 *   - Exports fsm_speaker_onn(), fsm_speaker_off(), fsm_add_card_controls()
 */

#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/kstrtox.h>
#include <linux/list.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <sound/soc.h>

#include "../../mediatek/common/mtk-sp-spk-amp.h"

#define FS15XX_REG_STATUS0	0x01
#define FS15XX_REG_DEV_ID	0x02
#define FS15XX_REG_REV		0x03
#define FS15XX_REG_DIGCTRL	0x06
#define FS15XX_REG_STATUS	0x0E
#define FS15XX_REG_SYSCTRL	0x10
#define FS15XX_REG_AUDIOCTRL	0x11
#define FS15XX_REG_ACCKEY	0x1F
#define FS15XX_REG_PLLCTRL	0xC0

#define FS15XX_ACCKEY_INIT	0x0091
#define FS15XX_ACCKEY_UNLOCK	0xCA91
#define FS15XX_ACCKEY_LOCK	0x0000
#define FS15XX_READY_STATUS	0x0003
#define FS15XX_FW_NAME		"fs1599.fsm"

#define FSM_DSC_DEV_INFO	0
#define FSM_DSC_SPK_INFO	1
#define FSM_DSC_REG_COMMON	2
#define FSM_DSC_REG_SCENES	3

#pragma pack(push, 1)
struct fsm_index {
	u16 offset;
	u16 type;
};

struct fsm_preset_header {
	u16 version;
	char customer[8];
	char project[8];
	u32 date;
	u16 size;
	u16 crc16;
	u16 ndev;
};

struct fsm_preset_file {
	struct fsm_preset_header hdr;
	struct fsm_index index[];
};

struct fsm_dev_list {
	u16 preset_ver;
	char project[8];
	char customer[8];
	u32 date;
	u16 data_len;
	u16 crc16;
	u16 len;
	u16 bus;
	u16 addr;
	u16 dev_type;
	u16 npreset;
	u16 reg_scenes;
	u16 eq_scenes;
	struct fsm_index index[];
};

struct fsm_reg_unit {
	u16 addr : 8;
	u16 pos  : 4;
	u16 len  : 4;
	u16 value;
};

struct fsm_reg_comm {
	u16 len;
	struct fsm_reg_unit reg[];
};

struct fsm_regs_unit {
	u16 scene;
	struct fsm_reg_unit reg;
};

struct fsm_reg_scene {
	u16 len;
	struct fsm_regs_unit regs[];
};
#pragma pack(pop)

struct fs15xx_dev {
	struct list_head list;
	struct i2c_client *client;
	struct device *dev;
	struct mutex lock;
	int rst_gpio;
	int irq_gpio;
	u16 dev_id;
	bool hw_inited;
	bool fw_applied;
	bool amp_on;
	u16 volume;
	u16 scene_mask;
	u32 scene_idx;
};

static DEFINE_MUTEX(fs15xx_list_lock);
static LIST_HEAD(fs15xx_dev_list);
static u8 *g_fsm_fw_buf;
static size_t g_fsm_fw_size;
static int g_fsm_amp_sel;
static int g_fsm_amp_switch;
static int g_fsm_scene_idx;
static int g_fsm_volume = 0xff;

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

static int fs15xx_reg_update_unit(struct fs15xx_dev *fsm,
				  const struct fsm_reg_unit *reg)
{
	u16 temp = 0, mask, val;
	int ret;

	if (reg->pos == 0 && reg->len == 15)
		return fs15xx_reg_write(fsm, reg->addr, reg->value);

	mask = (u16)(((1U << (reg->len + 1)) - 1U) << reg->pos);
	val = (u16)(reg->value << reg->pos);
	ret = fs15xx_reg_read(fsm, reg->addr, &temp);
	if (ret)
		return ret;
	temp = (u16)((~mask & temp) | (val & mask));
	return fs15xx_reg_write(fsm, reg->addr, temp);
}

static const struct fsm_dev_list *fs15xx_find_dev_list(u16 addr)
{
	const struct fsm_preset_file *pfile;
	const u8 *base;
	u16 idx;

	if (!g_fsm_fw_buf || g_fsm_fw_size < sizeof(*pfile))
		return NULL;

	pfile = (const struct fsm_preset_file *)g_fsm_fw_buf;
	base = g_fsm_fw_buf;

	for (idx = 0; idx < pfile->hdr.ndev; idx++) {
		size_t idx_off = sizeof(*pfile) + (size_t)idx * sizeof(struct fsm_index);
		u16 off, type;
		const struct fsm_dev_list *dl;

		if (idx_off + sizeof(struct fsm_index) > g_fsm_fw_size)
			break;
		type = pfile->index[idx].type;
		off = pfile->index[idx].offset;
		if (type != FSM_DSC_DEV_INFO)
			continue;
		if ((size_t)off + sizeof(*dl) > g_fsm_fw_size)
			continue;
		dl = (const struct fsm_dev_list *)(base + off);
		if (dl->addr == addr)
			return dl;
	}
	return NULL;
}

static const void *fs15xx_get_data_list(const struct fsm_dev_list *dl, u16 type)
{
	const u8 *idx_base;
	u16 i;

	if (!dl || !g_fsm_fw_buf)
		return NULL;

	idx_base = (const u8 *)dl->index;
	for (i = 0; i < dl->len; i++) {
		const u8 *entry = idx_base + (size_t)i * sizeof(struct fsm_index);
		const u8 *target;

		if (entry + sizeof(struct fsm_index) > g_fsm_fw_buf + g_fsm_fw_size)
			return NULL;
		if (dl->index[i].type == type) {
			target = idx_base + dl->index[i].offset;
			if (target + sizeof(u16) > g_fsm_fw_buf + g_fsm_fw_size)
				return NULL;
			return target;
		}
	}
	return NULL;
}

static int fs15xx_load_fw_locked(struct fs15xx_dev *fsm)
{
	const struct firmware *fw = NULL;
	int ret;

	if (g_fsm_fw_buf)
		return 0;

	ret = request_firmware(&fw, FS15XX_FW_NAME, fsm->dev);
	if (ret || !fw || fw->size < sizeof(struct fsm_preset_header)) {
		dev_warn(fsm->dev, "fs15xx request_firmware(%s) failed: %d\n",
			 FS15XX_FW_NAME, ret);
		if (fw)
			release_firmware(fw);
		return ret ? ret : -EINVAL;
	}

	g_fsm_fw_buf = kmemdup(fw->data, fw->size, GFP_KERNEL);
	g_fsm_fw_size = fw->size;
	release_firmware(fw);
	if (!g_fsm_fw_buf) {
		g_fsm_fw_size = 0;
		return -ENOMEM;
	}

	dev_info(fsm->dev, "fs15xx loaded %s (%zu bytes)\n",
		 FS15XX_FW_NAME, g_fsm_fw_size);
	return 0;
}

static int fs15xx_apply_preset_locked(struct fs15xx_dev *fsm, u16 scene_mask)
{
	const struct fsm_dev_list *dl;
	const struct fsm_reg_comm *rc;
	const struct fsm_reg_scene *rs;
	int ret = 0, i, applied = 0;

	ret = fs15xx_load_fw_locked(fsm);
	if (ret)
		return ret;

	dl = fs15xx_find_dev_list(fsm->client->addr);
	if (!dl) {
		dev_warn(fsm->dev, "fs15xx@0x%02x not found in %s\n",
			 fsm->client->addr, FS15XX_FW_NAME);
		return -ENOENT;
	}

	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_INIT);

	rc = fs15xx_get_data_list(dl, FSM_DSC_REG_COMMON);
	if (rc) {
		const u8 *end = g_fsm_fw_buf + g_fsm_fw_size;

		for (i = 0; i < rc->len; i++) {
			if ((const u8 *)&rc->reg[i + 1] > end)
				break;
			ret |= fs15xx_reg_update_unit(fsm, &rc->reg[i]);
			applied++;
		}
	}

	rs = fs15xx_get_data_list(dl, FSM_DSC_REG_SCENES);
	if (rs) {
		const u8 *end = g_fsm_fw_buf + g_fsm_fw_size;

		for (i = 0; i < rs->len; i++) {
			if ((const u8 *)&rs->regs[i + 1] > end)
				break;
			if ((rs->regs[i].scene & scene_mask) == 0)
				continue;
			ret |= fs15xx_reg_update_unit(fsm, &rs->regs[i].reg);
			applied++;
		}
	}

	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_LOCK);
	if (!ret) {
		fsm->fw_applied = true;
		fsm->scene_mask = scene_mask;
	}
	dev_info(fsm->dev, "fs15xx@0x%02x applied preset scene=0x%04x regs=%d ret=%d\n",
		 fsm->client->addr, scene_mask, applied, ret);
	return ret;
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
			fsm->hw_inited = true;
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
	int ret = 0, fw_ret = 0;

	mutex_lock(&fsm->lock);
	if (!fsm->hw_inited)
		fs15xx_reg_init(fsm);
	if (!fsm->fw_applied)
		fw_ret = fs15xx_apply_preset_locked(fsm, fsm->scene_mask ? fsm->scene_mask : 0x0001);

	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_UNLOCK);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_PLLCTRL, 0x0010);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_SYSCTRL, 0x0000);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_AUDIOCTRL, 0x00C0);
	usleep_range(10000, 10500);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_PLLCTRL, 0x0000);
	ret |= fs15xx_reg_write(fsm, FS15XX_REG_ACCKEY, FS15XX_ACCKEY_LOCK);
	if (!ret)
		fsm->amp_on = true;
	dev_info(fsm->dev, "fs15xx@0x%02x start_up scene=0x%04x fw_ret=%d ret=%d\n",
		 fsm->client->addr, fsm->scene_mask, fw_ret, ret);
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
	dev_info(fsm->dev, "fs15xx@0x%02x shut_down ret=%d\n",
		 fsm->client->addr, ret);
	mutex_unlock(&fsm->lock);
	return ret;
}

/* Callback registered with mtk-sp-spk-amp so Ext_Speaker_Amp Switch powers PAs */
static int fs15xx_ext_pa_set_profile(int dev_idx, char *profile)
{
	struct fs15xx_dev *fsm;
	int i = 0, ret = 0;
	bool turn_off = (!profile || !strcasecmp(profile, "Off"));

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list) {
		if (i == dev_idx) {
			if (turn_off)
				ret = fs15xx_shut_down(fsm);
			else
				ret = fs15xx_start_up(fsm);
			break;
		}
		i++;
	}
	mutex_unlock(&fs15xx_list_lock);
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

/* ---------------- Mixer controls matching stock snd-soc-fs1599 ---------------- */

static int fsm_scene_get(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = g_fsm_scene_idx;
	return 0;
}

static int fsm_scene_put(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	struct fs15xx_dev *fsm;
	int idx = ucontrol->value.integer.value[0];
	u16 mask;

	if (idx < 0)
		idx = 0;
	if (idx > 15)
		idx = 15;
	g_fsm_scene_idx = idx;
	mask = (u16)(1U << idx);

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list) {
		mutex_lock(&fsm->lock);
		fsm->scene_idx = idx;
		fs15xx_apply_preset_locked(fsm, mask);
		mutex_unlock(&fsm->lock);
	}
	mutex_unlock(&fs15xx_list_lock);
	return 0;
}

static int fsm_volume_get(struct snd_kcontrol *kcontrol,
			  struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = g_fsm_volume;
	return 0;
}

static int fsm_volume_put(struct snd_kcontrol *kcontrol,
			  struct snd_ctl_elem_value *ucontrol)
{
	g_fsm_volume = ucontrol->value.integer.value[0];
	return 0;
}

static int fsm_init_get(struct snd_kcontrol *kcontrol,
			struct snd_ctl_elem_value *ucontrol)
{
	struct fs15xx_dev *fsm;
	int inited = 0;

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list) {
		if (fsm->fw_applied)
			inited = 1;
	}
	mutex_unlock(&fs15xx_list_lock);
	ucontrol->value.integer.value[0] = inited;
	return 0;
}

static int fsm_init_put(struct snd_kcontrol *kcontrol,
			struct snd_ctl_elem_value *ucontrol)
{
	struct fs15xx_dev *fsm;

	mutex_lock(&fs15xx_list_lock);
	list_for_each_entry(fsm, &fs15xx_dev_list, list) {
		mutex_lock(&fsm->lock);
		fs15xx_reg_init(fsm);
		fs15xx_apply_preset_locked(fsm, fsm->scene_mask ? fsm->scene_mask : 0x0001);
		mutex_unlock(&fsm->lock);
	}
	mutex_unlock(&fs15xx_list_lock);
	return 0;
}

static int fsm_amp_select_get(struct snd_kcontrol *kcontrol,
			      struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = g_fsm_amp_sel;
	return 0;
}

static int fsm_amp_select_put(struct snd_kcontrol *kcontrol,
			      struct snd_ctl_elem_value *ucontrol)
{
	g_fsm_amp_sel = ucontrol->value.integer.value[0];
	return 0;
}

static int fsm_amp_switch_get(struct snd_kcontrol *kcontrol,
			      struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = g_fsm_amp_switch;
	return 0;
}

static int fsm_amp_switch_put(struct snd_kcontrol *kcontrol,
			      struct snd_ctl_elem_value *ucontrol)
{
	int val = ucontrol->value.integer.value[0] ? 1 : 0;

	g_fsm_amp_switch = val;
	if (val)
		fsm_speaker_onn();
	else
		fsm_speaker_off();
	return 0;
}

static const struct snd_kcontrol_new fsm_snd_controls[] = {
	SOC_SINGLE_EXT("FSM_Scene", SND_SOC_NOPM, 0, 15, 0,
		       fsm_scene_get, fsm_scene_put),
	SOC_SINGLE_EXT("FSM_Volume", SND_SOC_NOPM, 0, 0xff, 0,
		       fsm_volume_get, fsm_volume_put),
	SOC_SINGLE_EXT("FSM_Init", SND_SOC_NOPM, 0, 1, 0,
		       fsm_init_get, fsm_init_put),
	SOC_SINGLE_EXT("FSM_Amp_Select", SND_SOC_NOPM, 0, 3, 0,
		       fsm_amp_select_get, fsm_amp_select_put),
	SOC_SINGLE_EXT("FSM_Amp_Switch", SND_SOC_NOPM, 0, 1, 0,
		       fsm_amp_switch_get, fsm_amp_switch_put),
};

int fsm_add_card_controls(struct snd_soc_card *card)
{
	if (!card)
		return -EINVAL;
	return snd_soc_add_card_controls(card, fsm_snd_controls,
					 ARRAY_SIZE(fsm_snd_controls));
}
EXPORT_SYMBOL_GPL(fsm_add_card_controls);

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
	static const u8 regs[] = { 0x00, 0x01, 0x02, 0x03, 0x06, 0x0E, 0x10, 0x11, 0x18, 0x19, 0x21, 0x28, 0xC0 };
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
	u16 dev_id = 0, status0 = 0;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	fsm = devm_kzalloc(&client->dev, sizeof(*fsm), GFP_KERNEL);
	if (!fsm)
		return -ENOMEM;

	fsm->client = client;
	fsm->dev = &client->dev;
	fsm->scene_mask = 0x0001;
	mutex_init(&fsm->lock);
	i2c_set_clientdata(client, fsm);

	fsm->rst_gpio = of_get_named_gpio(client->dev.of_node, "fsm,rst-gpio", 0);
	fsm->irq_gpio = of_get_named_gpio(client->dev.of_node, "fsm,irq-gpio", 0);
	if (gpio_is_valid(fsm->rst_gpio)) {
		ret = devm_gpio_request_one(fsm->dev, fsm->rst_gpio,
					    GPIOF_OUT_INIT_LOW, "fs15xx_rst");
		if (ret)
			dev_warn(fsm->dev, "request rst gpio failed: %d\n", ret);
		usleep_range(10000, 10500);
		gpio_set_value(fsm->rst_gpio, 1);
		usleep_range(1000, 1500);
	}

	fs15xx_reg_read(fsm, FS15XX_REG_STATUS0, &status0);
	ret = fs15xx_reg_read(fsm, FS15XX_REG_DEV_ID, &dev_id);
	if (ret)
		return dev_err_probe(fsm->dev, ret,
				     "fs15xx@0x%02x read dev_id failed\n",
				     client->addr);
	fsm->dev_id = dev_id;
	dev_info(fsm->dev, "FS15xx detected at 0x%02x: dev_id=0x%04x stat0=0x%04x\n",
		 client->addr, dev_id, status0);

	fs15xx_reg_init(fsm);

	ret = sysfs_create_group(&fsm->dev->kobj, &fs15xx_attr_group);
	if (ret)
		dev_warn(fsm->dev, "sysfs_create_group failed: %d\n", ret);

	mutex_lock(&fs15xx_list_lock);
	list_add_tail(&fsm->list, &fs15xx_dev_list);
	mtk_spk_register_ext_pa(fs15xx_ext_pa_set_profile);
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
	if (list_empty(&fs15xx_dev_list)) {
		mtk_spk_register_ext_pa(NULL);
		kfree(g_fsm_fw_buf);
		g_fsm_fw_buf = NULL;
		g_fsm_fw_size = 0;
	}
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
