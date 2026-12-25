// SPDX-License-Identifier: GPL-2.0
/*
 * Awinic AW862XX / AW8622X LRA Haptic Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Matches dtbo_a fragment@26 awinic_haptic@58 on i2c6 (1101a000.i2c):
 *   compatible = "awinic,haptic_nv"
 *   reg = <0x58>
 *   reset-gpio = <&pio 159 0>
 *   irq-gpio = <&pio 14 0>
 *   aw8622x_vib_f0_pre = <0x92e> (2350 = 235.0 Hz)
 *
 * Matches vendor/bin/hw/android.hardware.vibrator-service.millennium,
 * vendor/etc/init/vibrator-millennium.rc, init.project.rc, and
 * vendor/etc/selinux/vendor_file_contexts:
 *   /sys/class/leds/vibrator_single/{activate,duration,index,...}
 *
 * Register initialization and RAM firmware loading verified against
 * stock 5.10 aw862xx_haptic.ko and /vendor/firmware/aw8622x_haptic.bin.
 */

#include <linux/atomic.h>
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/hrtimer.h>
#include <linux/i2c.h>
#include <linux/jiffies.h>
#include <linux/kstrtox.h>
#include <linux/leds.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/types.h>
#include <linux/workqueue.h>

/* AW862xx register map (verified against stock aw862xx_haptic.ko) */
#define AW862XX_REG_ID			0x00
#define AW862XX_REG_SRST		0x00
#define AW862XX_REG_SYSST		0x01
#define AW862XX_REG_SYSINT		0x02
#define AW862XX_REG_SYSINTM		0x03
#define AW862XX_REG_PLAYCFG2		0x07
#define AW862XX_REG_PLAYCFG3		0x08
#define AW862XX_REG_PLAYCFG4		0x09
#define AW862XX_REG_WAVCFG1		0x0A
#define AW862XX_REG_WAVCFG2		0x0B
#define AW862XX_REG_WAVCFG9		0x12
#define AW862XX_REG_CONTCFG5		0x1C
#define AW862XX_REG_CONTCFG6		0x1D
#define AW862XX_REG_CONTCFG7		0x1E
#define AW862XX_REG_CONTCFG9		0x20
#define AW862XX_REG_CONTCFG10		0x21
#define AW862XX_REG_CONTCFG13		0x24
#define AW862XX_REG_RTPCFG1		0x2D
#define AW862XX_REG_RTPCFG2		0x2E
#define AW862XX_REG_DETCFG2		0x3A
#define AW862XX_REG_GLBRD5		0x3F
#define AW862XX_REG_RAMADDRH		0x40
#define AW862XX_REG_RAMADDRL		0x41
#define AW862XX_REG_RAMDATA		0x42
#define AW862XX_REG_SYSCTRL1		0x43
#define AW862XX_REG_SYSCTRL2		0x44
#define AW862XX_REG_SYSCTRL3		0x45
#define AW862XX_REG_SYSCTRL7		0x49
#define AW862XX_REG_PWMCFG_4C		0x4C
#define AW862XX_REG_PWMCFG_4E		0x4E
#define AW862XX_REG_PWMCFG_51		0x51
#define AW862XX_REG_ANACFG8		0x58
#define AW862XX_REG_EFRD9		0x64
#define AW862XX_REG_TRIMCFG		0x77
#define AW862XX_REG_MAX			0x77

/* Known AW862xx chip IDs (reg 0x00) and eFuse IDs (reg 0x64) */
#define AW862XX_CHIPID_22X		0x00
#define AW862XX_CHIPID_214		0x01
#define AW862XX_CHIPID_24		0x24
#define AW862XX_EFID_223		0x01
#define AW862XX_EFID_224_5		0x41

/* Reg 0x00 software reset value */
#define AW862XX_SOFT_RESET		0xAA

/* Reg 0x08 PLAYCFG3 bits */
#define AW862XX_PLAY_MODE_MASK		GENMASK(1, 0)
#define AW862XX_PLAY_MODE_RAM		0x00
#define AW862XX_PLAY_MODE_RTP		0x01
#define AW862XX_PLAY_MODE_CONT		0x02
#define AW862XX_PLAYCFG3_AUTO_BRK_BIT	BIT(2)

/* Reg 0x09 PLAYCFG4 bits */
#define AW862XX_PLAYCFG4_GO		BIT(0)
#define AW862XX_PLAYCFG4_STOP		BIT(1)

/* Reg 0x12 WAVCFG9 loop nibble for slot 0 */
#define AW862XX_WAVLOOP_SLOT0_MASK	GENMASK(7, 4)
#define AW862XX_WAVLOOP_INF_SLOT0	0xF0

/* Reg 0x3F GLBRD5 state */
#define AW862XX_GLBRD_STATE_MASK	GENMASK(3, 0)
#define AW862XX_GLBRD_STANDBY		0x00

/* Reg 0x43 SYSCTRL1 bits */
#define AW862XX_SYSCTRL1_RAMINIT_BIT	BIT(3)
#define AW862XX_SYSCTRL1_VBAT_MODE_BIT	BIT(7)

/* Reg 0x44 SYSCTRL2 bits */
#define AW862XX_SYSCTRL2_STANDBY_BIT	BIT(6)
#define AW862XX_SYSCTRL2_LOW_MASK	GENMASK(1, 0)

/* Firmware & runtime constants */
#define AW862XX_RAM_FW_NAME		"aw8622x_haptic.bin"
#define AW862XX_RAM_BASE_MIN		0x0800
#define AW862XX_RAM_BASE_MAX		0x0FFF
#define AW862XX_RAM_CHUNK_SIZE		32
#define AW862XX_RAM_VERIFY_LEN		16
#define AW862XX_RAM_MAX_WAVES		64
#define AW862XX_RAM_RETRY_DELAY_MS	3000
#define AW862XX_RAM_RETRY_MAX		5
#define AW862XX_MAX_DURATION_MS		10000U
#define AW862XX_DEFAULT_DURATION_MS	50U
#define AW862XX_SEQ_SIZE		8
#define AW862XX_LOOP_REGS		4

enum aw_chip_type {
	AW_CHIP_UNKNOWN = 0,
	AW_CHIP_AW86223,
	AW_CHIP_AW86224_5,
	AW_CHIP_AW86214,
	AW_CHIP_AW8624,
};

enum aw_activate_mode {
	AW_MODE_STANDBY = 0,
	AW_MODE_RAM = 1,
	AW_MODE_RAM_LOOP = 2,
	AW_MODE_CONT = 3,
};

struct aw862xx_haptic {
	struct i2c_client *client;
	struct device *dev;
	struct led_classdev vib_dev;
	struct mutex lock;
	struct hrtimer timer;
	struct work_struct vib_work;
	struct delayed_work ram_work;
	atomic_t timer_expired;
	atomic_t shutting_down;

	int reset_gpio;
	int irq_gpio;
	u8 chip_id;
	u8 ef_id;
	enum aw_chip_type chip_type;

	u32 f0_pre;
	u32 gain;
	u32 duration_ms;
	u32 duration_time[3];
	u32 cont_drv1_lvl;
	u32 cont_drv2_lvl;
	u32 cont_brk_time;
	u32 cont_brk_gain;
	u32 cont_tset;
	u32 cont_bemf_set;
	u32 d2s_gain;
	u32 is_enabled_auto_brk;
	u8 sine_array[4];

	u8 seq[AW862XX_SEQ_SIZE];
	u8 loop[AW862XX_SEQ_SIZE];
	u32 index;
	u32 effect_id;
	u32 activate_mode;
	u8 ram_num;
	u16 ram_base_addr;
	u32 ram_retry;
	bool ram_init;
	bool stop_hw_on_timer;
	bool activate;
	bool state;
};

static struct aw862xx_haptic *aw_from_led_dev(struct device *dev)
{
	struct led_classdev *cdev = dev_get_drvdata(dev);

	return container_of(cdev, struct aw862xx_haptic, vib_dev);
}

static int aw_reg_read(struct aw862xx_haptic *aw, u8 reg, u8 *val)
{
	int ret = i2c_smbus_read_byte_data(aw->client, reg);

	if (ret < 0)
		return ret;
	*val = (u8)ret;
	return 0;
}

static int aw_reg_reads(struct aw862xx_haptic *aw, u8 reg, u8 *data, size_t len)
{
	u8 *buf;
	struct i2c_msg msgs[2];
	int ret;

	if (!len)
		return 0;

	buf = kmalloc(len + 1, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	buf[0] = reg;
	msgs[0].addr = aw->client->addr;
	msgs[0].flags = 0;
	msgs[0].len = 1;
	msgs[0].buf = &buf[0];

	msgs[1].addr = aw->client->addr;
	msgs[1].flags = I2C_M_RD;
	msgs[1].len = len;
	msgs[1].buf = &buf[1];

	ret = i2c_transfer(aw->client->adapter, msgs, ARRAY_SIZE(msgs));
	if (ret == (int)ARRAY_SIZE(msgs)) {
		memcpy(data, &buf[1], len);
		ret = 0;
	} else if (ret >= 0) {
		ret = -EIO;
	}

	kfree(buf);
	return ret;
}

static int aw_reg_write(struct aw862xx_haptic *aw, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(aw->client, reg, val);
}

static int aw_reg_writes(struct aw862xx_haptic *aw, u8 reg, const u8 *data, size_t len)
{
	u8 *buf;
	int ret;

	buf = kmalloc(len + 1, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	buf[0] = reg;
	if (len)
		memcpy(&buf[1], data, len);

	ret = i2c_master_send(aw->client, buf, len + 1);
	kfree(buf);
	if (ret < 0)
		return ret;
	return (ret == (int)(len + 1)) ? 0 : -EIO;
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
	usleep_range(2000, 2500);
	gpiod_set_raw_value_cansleep(rst, 1);
	usleep_range(8000, 8500);
}

static int aw_sw_reset(struct aw862xx_haptic *aw)
{
	int ret;

	ret = aw_reg_write(aw, AW862XX_REG_SRST, AW862XX_SOFT_RESET);
	if (ret)
		return ret;
	usleep_range(2000, 2500);
	return 0;
}

static const char *aw_chip_name(enum aw_chip_type type)
{
	switch (type) {
	case AW_CHIP_AW86223:
		return "AW86223";
	case AW_CHIP_AW86224_5:
		return "AW86224/5";
	case AW_CHIP_AW86214:
		return "AW86214";
	case AW_CHIP_AW8624:
		return "AW8624";
	default:
		return "UNKNOWN";
	}
}

static int aw_read_chipid(struct aw862xx_haptic *aw)
{
	int i, ret = -ENODEV;
	u8 id = 0, ef_id = 0;

	for (i = 0; i < 5; i++) {
		ret = aw_reg_read(aw, AW862XX_REG_ID, &id);
		if (ret == 0)
			break;
		usleep_range(2000, 3000);
	}
	if (ret)
		return ret;

	aw->chip_id = id;
	switch (id) {
	case AW862XX_CHIPID_22X:
		ret = aw_reg_read(aw, AW862XX_REG_EFRD9, &ef_id);
		if (ret)
			return ret;
		aw->ef_id = ef_id;
		if (ef_id == AW862XX_EFID_224_5) {
			aw->chip_type = AW_CHIP_AW86224_5;
		} else {
			if (ef_id != AW862XX_EFID_223)
				dev_warn(aw->dev, "unexpected ef_id=0x%02x, treating as AW86223\n",
					 ef_id);
			aw->chip_type = AW_CHIP_AW86223;
		}
		return 0;
	case AW862XX_CHIPID_214:
		ret = aw_reg_read(aw, AW862XX_REG_EFRD9, &ef_id);
		if (ret)
			return ret;
		aw->ef_id = ef_id;
		aw->chip_type = AW_CHIP_AW86214;
		return 0;
	case AW862XX_CHIPID_24:
		aw->chip_type = AW_CHIP_AW8624;
		return 0;
	default:
		dev_err(aw->dev, "unsupported chip_id=0x%02x\n", id);
		return -ENODEV;
	}
}

/* Matches stock aw862xx_play_stop() */
static int aw_haptic_stop(struct aw862xx_haptic *aw)
{
	u8 glb = 0;
	int i, ret;

	ret = aw_reg_write(aw, AW862XX_REG_PLAYCFG4, AW862XX_PLAYCFG4_STOP);
	if (ret)
		dev_warn(aw->dev, "stop PLAYCFG4 write failed: %d\n", ret);

	for (i = 0; i < 20; i++) {
		if (aw_reg_read(aw, AW862XX_REG_GLBRD5, &glb) == 0 &&
		    (glb & AW862XX_GLBRD_STATE_MASK) == AW862XX_GLBRD_STANDBY)
			break;
		usleep_range(2000, 2500);
	}

	if (i == 20) {
		aw_reg_update(aw, AW862XX_REG_SYSCTRL2,
			      AW862XX_SYSCTRL2_STANDBY_BIT,
			      AW862XX_SYSCTRL2_STANDBY_BIT);
		aw_reg_update(aw, AW862XX_REG_SYSCTRL2,
			      AW862XX_SYSCTRL2_STANDBY_BIT, 0);
	}

	aw->activate = false;
	aw->state = false;
	aw->stop_hw_on_timer = false;
	return ret;
}

static int aw_haptic_set_gain(struct aw862xx_haptic *aw, u8 gain)
{
	return aw_reg_write(aw, AW862XX_REG_PLAYCFG2, gain);
}

static int aw_haptic_set_play_mode(struct aw862xx_haptic *aw, u8 mode)
{
	return aw_reg_update(aw, AW862XX_REG_PLAYCFG3, AW862XX_PLAY_MODE_MASK, mode);
}

static int aw_haptic_set_wav_seq(struct aw862xx_haptic *aw, u8 slot, u8 seq)
{
	if (slot >= AW862XX_SEQ_SIZE)
		return -EINVAL;
	return aw_reg_write(aw, AW862XX_REG_WAVCFG1 + slot, seq);
}

static int aw_haptic_set_wav_loop(struct aw862xx_haptic *aw, u8 slot, u8 loop)
{
	u8 reg, mask, val;

	if (slot >= AW862XX_SEQ_SIZE)
		return -EINVAL;
	reg = AW862XX_REG_WAVCFG9 + (slot >> 1);
	if (slot & 1) {
		mask = GENMASK(3, 0);
		val = loop & 0x0F;
	} else {
		mask = GENMASK(7, 4);
		val = (loop & 0x0F) << 4;
	}
	return aw_reg_update(aw, reg, mask, val);
}

static int aw_haptic_set_repeat_seq(struct aw862xx_haptic *aw, u8 seq)
{
	int ret;

	ret = aw_haptic_set_wav_seq(aw, 0, seq);
	if (ret)
		return ret;
	ret = aw_haptic_set_wav_seq(aw, 1, 0);
	if (ret)
		return ret;
	return aw_reg_update(aw, AW862XX_REG_WAVCFG9,
			     AW862XX_WAVLOOP_SLOT0_MASK,
			     AW862XX_WAVLOOP_INF_SLOT0);
}

static int aw_haptic_go(struct aw862xx_haptic *aw)
{
	return aw_reg_write(aw, AW862XX_REG_PLAYCFG4, AW862XX_PLAYCFG4_GO);
}

/* Matches stock aw862xx_misc_para_init() */
static int aw_misc_para_init(struct aw862xx_haptic *aw)
{
	int ret;

	ret = aw_reg_update(aw, AW862XX_REG_ANACFG8, BIT(6), BIT(6));
	if (ret)
		return ret;
	ret = aw_reg_update(aw, AW862XX_REG_SYSCTRL7, BIT(6), BIT(6));
	if (ret)
		return ret;
	ret = aw_reg_writes(aw, AW862XX_REG_SYSCTRL3, aw->sine_array,
			    sizeof(aw->sine_array));
	if (ret)
		return ret;
	if (aw->d2s_gain) {
		ret = aw_reg_update(aw, AW862XX_REG_SYSCTRL7, GENMASK(2, 0),
				    (u8)(aw->d2s_gain & 0x07));
		if (ret)
			return ret;
	}
	ret = aw_reg_write(aw, AW862XX_REG_CONTCFG13,
			   (u8)(((aw->cont_tset & 0x0F) << 4) |
				(aw->cont_bemf_set & 0x0F)));
	if (ret)
		return ret;

	if (aw->chip_type == AW_CHIP_AW86223 ||
	    aw->chip_type == AW_CHIP_AW86224_5) {
		ret = aw_reg_update(aw, AW862XX_REG_RTPCFG1, BIT(4), BIT(4));
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_RTPCFG1, BIT(5), BIT(5));
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_PLAYCFG3,
				    AW862XX_PLAYCFG3_AUTO_BRK_BIT,
				    aw->is_enabled_auto_brk ?
					AW862XX_PLAYCFG3_AUTO_BRK_BIT : 0);
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_DETCFG2, GENMASK(4, 3), 0x10);
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_TRIMCFG, GENMASK(7, 6), 0xC0);
		if (ret)
			return ret;
		if (aw->cont_brk_time) {
			ret = aw_reg_write(aw, AW862XX_REG_CONTCFG10,
					   (u8)aw->cont_brk_time);
			if (ret)
				return ret;
		}
		ret = aw_reg_update(aw, AW862XX_REG_CONTCFG5, GENMASK(3, 0),
				    (u8)(aw->cont_brk_gain & 0x0F));
		if (ret)
			return ret;
	} else if (aw->chip_type == AW_CHIP_AW86214) {
		ret = aw_reg_update(aw, AW862XX_REG_RTPCFG1, BIT(5), 0);
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_RTPCFG1, BIT(4), BIT(4));
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_PLAYCFG3,
				    AW862XX_PLAYCFG3_AUTO_BRK_BIT,
				    AW862XX_PLAYCFG3_AUTO_BRK_BIT);
		if (ret)
			return ret;
		ret = aw_reg_write(aw, AW862XX_REG_CONTCFG10, 0x00);
		if (ret)
			return ret;
	}

	return aw_reg_update(aw, AW862XX_REG_SYSCTRL2,
			     AW862XX_SYSCTRL2_LOW_MASK, 0x02);
}

/* Matches stock aw862xx_vbat_mode_config(AW_CONT_VBAT_SW_COMP_MODE) */
static int aw_vbat_mode_config(struct aw862xx_haptic *aw, bool hw_comp)
{
	return aw_reg_update(aw, AW862XX_REG_SYSCTRL1,
			     AW862XX_SYSCTRL1_VBAT_MODE_BIT,
			     hw_comp ? AW862XX_SYSCTRL1_VBAT_MODE_BIT : 0);
}

/* Matches stock aw862xx_protect_config(1, 0) / (0, 0) */
static int aw_protect_config(struct aw862xx_haptic *aw, bool enable)
{
	int ret;

	if (enable) {
		ret = aw_reg_update(aw, AW862XX_REG_PWMCFG_51, BIT(3), 0);
		if (ret)
			return ret;
		ret = aw_reg_update(aw, AW862XX_REG_PWMCFG_4C, BIT(7), BIT(7));
		if (ret)
			return ret;
		return aw_reg_update(aw, AW862XX_REG_PWMCFG_4E, BIT(7), BIT(7));
	}

	ret = aw_reg_update(aw, AW862XX_REG_PWMCFG_51, BIT(3), BIT(3));
	if (ret)
		return ret;
	ret = aw_reg_update(aw, AW862XX_REG_PWMCFG_4C, BIT(7), 0);
	if (ret)
		return ret;
	return aw_reg_update(aw, AW862XX_REG_PWMCFG_4E, BIT(7), 0);
}

static int aw_raminit(struct aw862xx_haptic *aw, bool enable)
{
	return aw_reg_update(aw, AW862XX_REG_SYSCTRL1,
			     AW862XX_SYSCTRL1_RAMINIT_BIT,
			     enable ? AW862XX_SYSCTRL1_RAMINIT_BIT : 0);
}

static int aw_set_base_addr(struct aw862xx_haptic *aw, u16 base_addr)
{
	int ret;

	ret = aw_reg_update(aw, AW862XX_REG_RTPCFG1, GENMASK(3, 0),
			    (u8)(base_addr >> 8));
	if (ret)
		return ret;
	return aw_reg_write(aw, AW862XX_REG_RTPCFG2, (u8)(base_addr & 0xFF));
}

static int aw_set_ram_addr(struct aw862xx_haptic *aw, u16 addr)
{
	u8 buf[2] = { (u8)(addr >> 8), (u8)(addr & 0xFF) };

	return aw_reg_writes(aw, AW862XX_REG_RAMADDRH, buf, sizeof(buf));
}

static int aw_load_ram_fw(struct aw862xx_haptic *aw)
{
	const struct firmware *fw = NULL;
	const u8 *ram_data;
	u8 verify[AW862XX_RAM_VERIFY_LEN];
	u16 hdr_sum, calc_sum = 0, base_addr, first_start;
	size_t ram_len, off, chunk, vlen;
	int ret, num;

	if (atomic_read(&aw->shutting_down))
		return -ESHUTDOWN;

	ret = request_firmware_direct(&fw, AW862XX_RAM_FW_NAME, aw->dev);
	if (ret) {
		dev_dbg(aw->dev, "request_firmware_direct(%s) failed: %d\n",
			AW862XX_RAM_FW_NAME, ret);
		return ret;
	}

	if (fw->size < 9) {
		dev_err(aw->dev, "firmware %s too small (%zu)\n",
			AW862XX_RAM_FW_NAME, fw->size);
		ret = -EINVAL;
		goto out_rel;
	}

	hdr_sum = ((u16)fw->data[0] << 8) | fw->data[1];
	for (off = 2; off < fw->size; off++)
		calc_sum += fw->data[off];

	if (calc_sum != hdr_sum) {
		dev_err(aw->dev, "fw checksum mismatch: calc=0x%04x hdr=0x%04x\n",
			calc_sum, hdr_sum);
		ret = -EINVAL;
		goto out_rel;
	}

	base_addr = ((u16)fw->data[2] << 8) | fw->data[3];
	if (base_addr < AW862XX_RAM_BASE_MIN || base_addr > AW862XX_RAM_BASE_MAX) {
		dev_err(aw->dev, "invalid ram base_addr=0x%04x\n", base_addr);
		ret = -EINVAL;
		goto out_rel;
	}

	ram_data = fw->data + 4;
	ram_len = fw->size - 4;
	first_start = ((u16)ram_data[1] << 8) | ram_data[2];
	if (first_start <= base_addr + 1 ||
	    (size_t)(first_start - base_addr) >= ram_len ||
	    ((first_start - base_addr - 1) % 4)) {
		dev_err(aw->dev, "invalid wave table header start=0x%04x base=0x%04x\n",
			first_start, base_addr);
		ret = -EINVAL;
		goto out_rel;
	}

	num = (first_start - base_addr - 1) / 4;
	if (num < 1 || num > AW862XX_RAM_MAX_WAVES) {
		dev_err(aw->dev, "invalid ram wave count: %d\n", num);
		ret = -EINVAL;
		goto out_rel;
	}

	mutex_lock(&aw->lock);
	if (atomic_read(&aw->shutting_down)) {
		ret = -ESHUTDOWN;
		goto out_unlock;
	}
	aw_haptic_stop(aw);
	ret = aw_raminit(aw, true);
	if (ret)
		goto out_unlock;

	ret = aw_set_base_addr(aw, base_addr);
	if (ret)
		goto out_ram_off;

	ret = aw_set_ram_addr(aw, base_addr);
	if (ret)
		goto out_ram_off;

	for (off = 0; off < ram_len; off += chunk) {
		chunk = min_t(size_t, ram_len - off, AW862XX_RAM_CHUNK_SIZE);
		ret = aw_reg_writes(aw, AW862XX_REG_RAMDATA, ram_data + off, chunk);
		if (ret)
			goto out_ram_off;
	}

	vlen = min_t(size_t, ram_len, sizeof(verify));
	ret = aw_set_ram_addr(aw, base_addr);
	if (ret)
		goto out_ram_off;

	ret = aw_reg_reads(aw, AW862XX_REG_RAMDATA, verify, vlen);
	if (ret)
		goto out_ram_off;

	if (memcmp(verify, ram_data, vlen) != 0) {
		dev_err(aw->dev, "ram verify failed (base=0x%04x)\n", base_addr);
		ret = -EIO;
		goto out_ram_off;
	}

	aw->ram_base_addr = base_addr;
	aw->ram_num = (u8)num;
	aw->ram_init = true;
	if (aw->activate_mode == AW_MODE_STANDBY)
		aw->activate_mode = AW_MODE_RAM;

	dev_info(aw->dev, "loaded %s: %zu B, base=0x%04x, waves=%u, sum=0x%04x\n",
		 AW862XX_RAM_FW_NAME, ram_len, base_addr, aw->ram_num, calc_sum);

out_ram_off:
	aw_raminit(aw, false);
out_unlock:
	mutex_unlock(&aw->lock);
out_rel:
	release_firmware(fw);
	return ret;
}

static void aw_ram_work_fn(struct work_struct *work)
{
	struct aw862xx_haptic *aw =
		container_of(work, struct aw862xx_haptic, ram_work.work);
	int ret;

	if (atomic_read(&aw->shutting_down))
		return;

	ret = aw_load_ram_fw(aw);
	if (ret && !atomic_read(&aw->shutting_down) &&
	    aw->ram_retry < AW862XX_RAM_RETRY_MAX) {
		aw->ram_retry++;
		schedule_delayed_work(&aw->ram_work,
				      msecs_to_jiffies(AW862XX_RAM_RETRY_DELAY_MS));
	} else if (ret && !atomic_read(&aw->shutting_down)) {
		dev_warn(aw->dev,
			 "RAM firmware unavailable after %u retries (%d); using CONT mode fallback\n",
			 aw->ram_retry, ret);
	}
}

static int aw_haptic_play_cont(struct aw862xx_haptic *aw, u32 duration_ms)
{
	int ret;

	ret = aw_haptic_set_gain(aw, (u8)aw->gain);
	if (ret)
		return ret;
	ret = aw_haptic_set_play_mode(aw, AW862XX_PLAY_MODE_CONT);
	if (ret)
		return ret;
	ret = aw_reg_write(aw, AW862XX_REG_CONTCFG6, (u8)aw->cont_drv1_lvl);
	if (ret)
		return ret;
	ret = aw_reg_write(aw, AW862XX_REG_CONTCFG7, (u8)aw->cont_drv2_lvl);
	if (ret)
		return ret;
	ret = aw_reg_write(aw, AW862XX_REG_CONTCFG9, 0xFF);
	if (ret)
		return ret;
	ret = aw_haptic_go(aw);
	if (ret)
		return ret;

	aw->stop_hw_on_timer = true;
	aw->activate = true;
	aw->state = true;
	atomic_set(&aw->timer_expired, 0);
	hrtimer_start(&aw->timer, ms_to_ktime(duration_ms), HRTIMER_MODE_REL);
	return 0;
}

static int aw_haptic_play_ram(struct aw862xx_haptic *aw, u8 seq, bool loop,
			      u32 duration_ms)
{
	int ret;

	if (loop) {
		ret = aw_haptic_set_repeat_seq(aw, seq);
	} else {
		ret = aw_haptic_set_wav_seq(aw, 0, seq);
		if (!ret)
			ret = aw_haptic_set_wav_seq(aw, 1, 0);
		if (!ret)
			ret = aw_haptic_set_wav_loop(aw, 0, 0);
	}
	if (ret)
		return ret;

	ret = aw_haptic_set_gain(aw, (u8)aw->gain);
	if (ret)
		return ret;
	ret = aw_haptic_set_play_mode(aw, AW862XX_PLAY_MODE_RAM);
	if (ret)
		return ret;
	ret = aw_haptic_go(aw);
	if (ret)
		return ret;

	aw->stop_hw_on_timer = loop;
	aw->activate = true;
	aw->state = true;
	atomic_set(&aw->timer_expired, 0);
	hrtimer_start(&aw->timer,
		      ms_to_ktime(loop ? duration_ms : max(duration_ms, 35U)),
		      HRTIMER_MODE_REL);
	return 0;
}

static int aw_haptic_play_go(struct aw862xx_haptic *aw, u32 duration_ms)
{
	u32 dur = duration_ms ? min(duration_ms, AW862XX_MAX_DURATION_MS) :
				AW862XX_DEFAULT_DURATION_MS;
	u8 seq = (u8)aw->effect_id;

	aw_haptic_stop(aw);

	if (aw->ram_init && seq >= 1 && seq <= aw->ram_num) {
		if (aw->activate_mode == AW_MODE_RAM)
			return aw_haptic_play_ram(aw, seq, false, dur);
		if (aw->activate_mode == AW_MODE_RAM_LOOP)
			return aw_haptic_play_ram(aw, seq, true, dur);
	}

	return aw_haptic_play_cont(aw, dur);
}

static enum hrtimer_restart aw_timer_func(struct hrtimer *timer)
{
	struct aw862xx_haptic *aw =
		container_of(timer, struct aw862xx_haptic, timer);

	atomic_set(&aw->timer_expired, 1);
	schedule_work(&aw->vib_work);
	return HRTIMER_NORESTART;
}

static void aw_vib_work(struct work_struct *work)
{
	struct aw862xx_haptic *aw =
		container_of(work, struct aw862xx_haptic, vib_work);

	mutex_lock(&aw->lock);
	if (atomic_xchg(&aw->timer_expired, 0)) {
		if (aw->stop_hw_on_timer) {
			aw_haptic_stop(aw);
		} else {
			aw->activate = false;
			aw->state = false;
		}
	}
	mutex_unlock(&aw->lock);
}

static int aw_vib_brightness_set_blocking(struct led_classdev *cdev,
					  enum led_brightness val)
{
	struct aw862xx_haptic *aw =
		container_of(cdev, struct aw862xx_haptic, vib_dev);
	int ret = 0;

	mutex_lock(&aw->lock);
	atomic_set(&aw->timer_expired, 0);
	hrtimer_cancel(&aw->timer);
	if (val > 0)
		ret = aw_haptic_play_go(aw, aw->duration_ms);
	else
		ret = aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
	return ret;
}

/* ---------------- Sysfs (under /sys/class/leds/vibrator_single/) ---------------- */

static ssize_t state_show(struct device *dev,
			  struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%d\n", aw->state);
}

static ssize_t state_store(struct device *dev,
			   struct device_attribute *attr,
			   const char *buf, size_t count)
{
	return count;
}
static DEVICE_ATTR_RW(state);

static ssize_t activate_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%d\n", aw->activate);
}

static ssize_t activate_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;
	int ret;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	mutex_lock(&aw->lock);
	atomic_set(&aw->timer_expired, 0);
	hrtimer_cancel(&aw->timer);
	if (val)
		ret = aw_haptic_play_go(aw, aw->duration_ms);
	else
		ret = aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
	if (ret)
		dev_warn(aw->dev, "activate(%u) failed: %d\n", val, ret);
	return ret ? ret : count;
}
static DEVICE_ATTR_RW(activate);

static ssize_t activate_mode_show(struct device *dev,
				  struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%u\n", aw->activate_mode);
}

static ssize_t activate_mode_store(struct device *dev,
				   struct device_attribute *attr,
				   const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	if (val > AW_MODE_CONT)
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw->activate_mode = val;
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(activate_mode);

static ssize_t duration_show(struct device *dev,
			     struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%u\n", aw->duration_ms);
}

static ssize_t duration_store(struct device *dev,
			      struct device_attribute *attr,
			      const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw->duration_ms = min(val, AW862XX_MAX_DURATION_MS);
	/*
	 * Matches stock aw862xx_haptic.ko duration_store() mapping for
	 * aw8622x_vib_duration_time = <30 60 90> and vibrator-millennium
	 * perform() sequences (e.g. CLICK sends index=2 which is silent in
	 * aw8622x_haptic.bin, then duration=15 -> wave 3; DOUBLE_CLICK sends
	 * index=6, then duration=60 -> wave 4 loop).
	 */
	if (val > 0) {
		if (aw->ram_init && aw->ram_num >= 1) {
			if (val < aw->duration_time[0]) {
				aw->activate_mode = AW_MODE_RAM;
				aw->effect_id = min_t(u32, 3, aw->ram_num);
			} else if (val < aw->duration_time[1]) {
				aw->activate_mode = AW_MODE_RAM;
				aw->effect_id = 1;
			} else if (val < aw->duration_time[2]) {
				aw->activate_mode = AW_MODE_RAM_LOOP;
				aw->effect_id = min_t(u32, 4, aw->ram_num);
			} else {
				aw->activate_mode = AW_MODE_CONT;
			}
		} else {
			aw->activate_mode = AW_MODE_CONT;
		}
	}
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(duration);

static ssize_t index_show(struct device *dev,
			  struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%u\n", aw->index);
}

static ssize_t index_store(struct device *dev,
			   struct device_attribute *attr,
			   const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	mutex_lock(&aw->lock);
	if (val == 0) {
		aw->index = 0;
		aw->effect_id = 0;
	} else if (aw->ram_init && val > aw->ram_num) {
		/* Match stock index_store(): log and succeed so HAL proceeds to duration */
		dev_dbg(aw->dev, "index %u > ram_num %u, ignoring\n",
			val, aw->ram_num);
	} else {
		aw->index = val;
		aw->effect_id = val;
		aw->seq[0] = (u8)val;
		if (aw->ram_init)
			aw->activate_mode = AW_MODE_RAM;
	}
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(index);

static ssize_t gain_show(struct device *dev,
			 struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "0x%02x\n", aw->gain);
}

static ssize_t gain_store(struct device *dev,
			  struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw->gain = min(val, 0xFFU);
	aw_haptic_set_gain(aw, (u8)aw->gain);
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(gain);

static ssize_t seq_show(struct device *dev,
			struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	int i, len = 0;

	mutex_lock(&aw->lock);
	for (i = 0; i < AW862XX_SEQ_SIZE; i++) {
		aw_reg_read(aw, AW862XX_REG_WAVCFG1 + i, &aw->seq[i]);
		len += sysfs_emit_at(buf, len, "seq%d: 0x%02x\n", i + 1, aw->seq[i]);
	}
	mutex_unlock(&aw->lock);
	return len;
}

static ssize_t seq_store(struct device *dev,
			 struct device_attribute *attr,
			 const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 slot, val;

	if (sscanf(buf, "%x %x", &slot, &val) != 2 ||
	    slot >= AW862XX_SEQ_SIZE || val > 0x7F)
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw->seq[slot] = (u8)val;
	if (slot == 0)
		aw->effect_id = val;
	aw_haptic_set_wav_seq(aw, (u8)slot, (u8)val);
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(seq);

static ssize_t loop_show(struct device *dev,
			 struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u8 reg_val = 0;
	int i, len = 0;

	mutex_lock(&aw->lock);
	for (i = 0; i < AW862XX_LOOP_REGS; i++) {
		aw_reg_read(aw, AW862XX_REG_WAVCFG9 + i, &reg_val);
		aw->loop[i * 2] = (reg_val >> 4) & 0x0F;
		aw->loop[i * 2 + 1] = reg_val & 0x0F;
		len += sysfs_emit_at(buf, len, "seq%d_loop: 0x%02x\n",
				     i * 2 + 1, aw->loop[i * 2]);
		len += sysfs_emit_at(buf, len, "seq%d_loop: 0x%02x\n",
				     i * 2 + 2, aw->loop[i * 2 + 1]);
	}
	mutex_unlock(&aw->lock);
	return len;
}

static ssize_t loop_store(struct device *dev,
			  struct device_attribute *attr,
			  const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 slot, val;

	if (sscanf(buf, "%x %x", &slot, &val) != 2 ||
	    slot >= AW862XX_SEQ_SIZE || val > 0x0F)
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw->loop[slot] = (u8)val;
	aw_haptic_set_wav_loop(aw, (u8)slot, (u8)val);
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(loop);

static ssize_t ram_num_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%u\n", aw->ram_num);
}
static DEVICE_ATTR_RO(ram_num);

static ssize_t ram_update_show(struct device *dev,
			       struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%d\n", aw->ram_init);
}

static ssize_t ram_update_store(struct device *dev,
				struct device_attribute *attr,
				const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 val;

	if (kstrtou32(buf, 0, &val))
		return -EINVAL;

	if (val)
		aw_load_ram_fw(aw);
	return count;
}
static DEVICE_ATTR_RW(ram_update);

static ssize_t f0_show(struct device *dev,
		       struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "%u\n", aw->f0_pre);
}
static DEVICE_ATTR_RO(f0);

static ssize_t chip_id_show(struct device *dev,
			    struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);

	return sysfs_emit(buf, "0x%02x\n", aw->chip_id);
}
static DEVICE_ATTR_RO(chip_id);

static ssize_t reg_show(struct device *dev,
			struct device_attribute *attr, char *buf)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u8 val = 0;
	int i, len = 0;

	mutex_lock(&aw->lock);
	for (i = 0; i <= AW862XX_REG_MAX; i++) {
		if (aw_reg_read(aw, (u8)i, &val) == 0)
			len += sysfs_emit_at(buf, len, "reg:0x%02X=0x%02X\n",
					     i, val);
	}
	mutex_unlock(&aw->lock);
	return len;
}

static ssize_t reg_store(struct device *dev,
			 struct device_attribute *attr,
			 const char *buf, size_t count)
{
	struct aw862xx_haptic *aw = aw_from_led_dev(dev);
	u32 reg, val;

	if (sscanf(buf, "%x %x", &reg, &val) != 2 ||
	    reg > AW862XX_REG_MAX || val > 0xFF)
		return -EINVAL;

	mutex_lock(&aw->lock);
	aw_reg_write(aw, (u8)reg, (u8)val);
	mutex_unlock(&aw->lock);
	return count;
}
static DEVICE_ATTR_RW(reg);

static struct attribute *aw_vib_attrs[] = {
	&dev_attr_state.attr,
	&dev_attr_activate.attr,
	&dev_attr_activate_mode.attr,
	&dev_attr_duration.attr,
	&dev_attr_index.attr,
	&dev_attr_gain.attr,
	&dev_attr_seq.attr,
	&dev_attr_loop.attr,
	&dev_attr_ram_num.attr,
	&dev_attr_ram_update.attr,
	&dev_attr_f0.attr,
	&dev_attr_chip_id.attr,
	&dev_attr_reg.attr,
	NULL,
};
ATTRIBUTE_GROUPS(aw_vib);

/* ---------------- DT / Probe / Remove / Shutdown ---------------- */

static void aw_parse_dt(struct aw862xx_haptic *aw, struct device_node *np)
{
	u32 sine[4];

	if (!np) {
		aw->reset_gpio = -1;
		aw->irq_gpio = -1;
		return;
	}

	aw->reset_gpio = of_get_named_gpio(np, "reset-gpio", 0);
	aw->irq_gpio = of_get_named_gpio(np, "irq-gpio", 0);

	of_property_read_u32(np, "aw8622x_vib_f0_pre", &aw->f0_pre);
	of_property_read_u32(np, "aw8622x_vib_cont_drv1_lvl", &aw->cont_drv1_lvl);
	of_property_read_u32(np, "aw8622x_vib_cont_drv2_lvl", &aw->cont_drv2_lvl);
	of_property_read_u32(np, "aw8622x_vib_cont_brk_time", &aw->cont_brk_time);
	of_property_read_u32(np, "aw8622x_vib_cont_brk_gain", &aw->cont_brk_gain);
	of_property_read_u32(np, "aw8622x_vib_cont_tset", &aw->cont_tset);
	of_property_read_u32(np, "aw8622x_vib_cont_bemf_set", &aw->cont_bemf_set);
	of_property_read_u32(np, "aw8622x_vib_d2s_gain", &aw->d2s_gain);
	of_property_read_u32(np, "aw8622x_vib_is_enabled_auto_brk",
			     &aw->is_enabled_auto_brk);
	of_property_read_u32_array(np, "aw8622x_vib_duration_time",
				   aw->duration_time, ARRAY_SIZE(aw->duration_time));

	if (of_property_read_u32_array(np, "aw8622x_vib_sine_array",
				       sine, ARRAY_SIZE(sine)) == 0) {
		aw->sine_array[0] = (u8)sine[0];
		aw->sine_array[1] = (u8)sine[1];
		aw->sine_array[2] = (u8)sine[2];
		aw->sine_array[3] = (u8)sine[3];
	}

	aw->cont_drv1_lvl = min(aw->cont_drv1_lvl, 0x7FU);
	aw->cont_drv2_lvl = min(aw->cont_drv2_lvl, 0x7FU);
	if (!aw->duration_time[0] ||
	    aw->duration_time[1] <= aw->duration_time[0] ||
	    aw->duration_time[2] <= aw->duration_time[1]) {
		aw->duration_time[0] = 30;
		aw->duration_time[1] = 60;
		aw->duration_time[2] = 90;
	}
}

static int aw_i2c_probe(struct i2c_client *client)
{
	struct aw862xx_haptic *aw;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	aw = devm_kzalloc(&client->dev, sizeof(*aw), GFP_KERNEL);
	if (!aw)
		return -ENOMEM;

	aw->client = client;
	aw->dev = &client->dev;
	aw->gain = 0x80;
	aw->duration_ms = AW862XX_DEFAULT_DURATION_MS;
	aw->f0_pre = 2350;
	aw->cont_drv1_lvl = 0x7F;
	aw->cont_drv2_lvl = 0x36;
	aw->cont_brk_time = 0x06;
	aw->cont_brk_gain = 0x08;
	aw->cont_tset = 0x06;
	aw->cont_bemf_set = 0x02;
	aw->d2s_gain = 0x05;
	aw->sine_array[0] = 0x05;
	aw->sine_array[1] = 0xB2;
	aw->sine_array[2] = 0xFF;
	aw->sine_array[3] = 0xEF;
	aw->duration_time[0] = 30;
	aw->duration_time[1] = 60;
	aw->duration_time[2] = 90;
	aw->activate_mode = AW_MODE_CONT;
	aw->effect_id = 1;
	aw->index = 0;

	mutex_init(&aw->lock);
	atomic_set(&aw->timer_expired, 0);
	atomic_set(&aw->shutting_down, 0);
	INIT_WORK(&aw->vib_work, aw_vib_work);
	INIT_DELAYED_WORK(&aw->ram_work, aw_ram_work_fn);
	hrtimer_init(&aw->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	aw->timer.function = aw_timer_func;
	i2c_set_clientdata(client, aw);

	aw_parse_dt(aw, client->dev.of_node);

	if (gpio_is_valid(aw->reset_gpio)) {
		ret = devm_gpio_request_one(aw->dev, aw->reset_gpio,
					    GPIOF_OUT_INIT_HIGH, "aw_rst");
		if (ret)
			dev_warn(aw->dev, "request reset gpio %d failed: %d\n",
				 aw->reset_gpio, ret);
		else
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

	ret = aw_sw_reset(aw);
	if (ret)
		return dev_err_probe(aw->dev, ret, "sw_reset failed\n");

	mutex_lock(&aw->lock);
	ret = aw_misc_para_init(aw);
	if (!ret)
		ret = aw_vbat_mode_config(aw, false);
	if (!ret)
		aw_haptic_stop(aw);
	if (!ret)
		ret = aw_protect_config(aw, true);
	if (!ret)
		ret = aw_haptic_set_gain(aw, (u8)aw->gain);
	mutex_unlock(&aw->lock);
	if (ret)
		return dev_err_probe(aw->dev, ret, "hw init failed\n");

	dev_info(aw->dev,
		 "%s haptic ready: chip_id=0x%02x ef_id=0x%02x f0_pre=%u drv=(0x%02x,0x%02x)\n",
		 aw_chip_name(aw->chip_type), aw->chip_id, aw->ef_id,
		 aw->f0_pre, aw->cont_drv1_lvl, aw->cont_drv2_lvl);

	/*
	 * Register as "vibrator_single" with attrs attached before uevent so
	 * vibrator-millennium, init.project.rc chown, and sysfs_vibrator
	 * SELinux contexts all match without colliding with regulator_vibrator.
	 */
	aw->vib_dev.name = "vibrator_single";
	aw->vib_dev.brightness_set_blocking = aw_vib_brightness_set_blocking;
	aw->vib_dev.max_brightness = 255;
	aw->vib_dev.groups = aw_vib_groups;
	ret = devm_led_classdev_register_ext(aw->dev, &aw->vib_dev, NULL);
	if (ret)
		return dev_err_probe(aw->dev, ret,
				     "register vibrator_single failed\n");

	schedule_delayed_work(&aw->ram_work,
			      msecs_to_jiffies(AW862XX_RAM_RETRY_DELAY_MS));
	return 0;
}

static void aw_i2c_remove(struct i2c_client *client)
{
	struct aw862xx_haptic *aw = i2c_get_clientdata(client);

	if (!aw)
		return;
	atomic_set(&aw->shutting_down, 1);
	cancel_delayed_work_sync(&aw->ram_work);
	atomic_set(&aw->timer_expired, 0);
	hrtimer_cancel(&aw->timer);
	cancel_work_sync(&aw->vib_work);
	mutex_lock(&aw->lock);
	aw_haptic_stop(aw);
	mutex_unlock(&aw->lock);
}

static void aw_i2c_shutdown(struct i2c_client *client)
{
	struct aw862xx_haptic *aw = i2c_get_clientdata(client);

	if (!aw)
		return;
	atomic_set(&aw->shutting_down, 1);
	cancel_delayed_work(&aw->ram_work);
	atomic_set(&aw->timer_expired, 0);
	hrtimer_cancel(&aw->timer);
	cancel_work_sync(&aw->vib_work);
	if (mutex_trylock(&aw->lock)) {
		aw_haptic_stop(aw);
		mutex_unlock(&aw->lock);
	}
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
	.shutdown = aw_i2c_shutdown,
	.id_table = aw_i2c_id,
	.driver = {
		.name = "haptic_nv",
		.of_match_table = aw_of_match,
	},
};

module_i2c_driver(aw_i2c_driver);

MODULE_DESCRIPTION("AWINIC AW862xx Haptic Driver (X678B 6.12)");
MODULE_LICENSE("GPL");
