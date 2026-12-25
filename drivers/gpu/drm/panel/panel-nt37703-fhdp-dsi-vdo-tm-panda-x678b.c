// SPDX-License-Identifier: GPL-2.0
/*
 * Novatek NT37703 Tianma Panda FHD+ 120Hz AMOLED DSI video mode panel driver
 * for Infinix Note 30 Pro (X678B / MT6789).
 *
 * Register sequences, timings, DSC parameters, power sequencing, and backlight
 * mapping extracted from the stock X678B kernel module
 * (nt37703_fhdp_dsi_vdo_tm_panda_120hz_x678b.ko) and ported to Linux 6.12
 * MediaTek DRM v2 (mtk_panel_ext).
 */

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_graph.h>
#include <linux/platform_device.h>
#include <video/mipi_display.h>

#include <drm/drm_device.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>

#include "mtk_panel_ext.h"
#include "mtk_drm_graphics_base.h"

#define REGFLAG_DELAY        0xfffc
#define REGFLAG_END_OF_TABLE 0xfffd

#define FRAME_WIDTH          1080
#define FRAME_HEIGHT         2400

#define HFP                  24
#define HSA                  8
#define HBP                  50

#define VSA                  2
#define VBP                  10
#define VFP_120HZ            20
#define VFP_90HZ             780
#define VFP_60HZ             2452

#define PHYSICAL_WIDTH_UM    69552
#define PHYSICAL_HEIGHT_UM   154560

#define NT37703_MODE_FLAGS   (MIPI_DSI_MODE_VIDEO | \
			      MIPI_DSI_MODE_VIDEO_SYNC_PULSE | \
			      MIPI_DSI_MODE_NO_EOT_PACKET | \
			      MIPI_DSI_CLOCK_NON_CONTINUOUS | \
			      MIPI_DSI_MODE_LPM)

struct lcm {
	struct device *dev;
	struct drm_panel panel;
	struct backlight_device *backlight;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *vci_gpio;
	struct gpio_desc *dvdd_gpio;
	struct gpio_desc *avdd_gpio;
	bool prepared;
	bool enabled;
	int error;
};

struct lcm_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[120];
};

static bool g_dim_enable;
static bool g_need_dim_enable;
static bool g_aod_enable;
static bool g_recovery_boot;
static bool g_recovery_bl_restored;
static unsigned int g_last_bl_level;
static unsigned int g_lcm_fresh_mode;
static ktime_t g_lcm_unprepare_ktime;

static char bl_tb0[] = { 0x51, 0x0c, 0x7d };
static char bl_dim[] = { 0x53, 0x28 };
static char bl_frc[] = { 0x8b, 0x80 };

static inline struct lcm *panel_to_lcm(struct drm_panel *panel)
{
	return container_of(panel, struct lcm, panel);
}

static void lcm_dcs_write(struct lcm *ctx, const void *data, size_t len)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	const u8 *bytes = data;
	ssize_t ret;

	if (ctx->error < 0)
		return;

	/* Match stock nt37703.ko push_table (0x16e0): cmd > 0xaf uses generic write */
	if (len > 0 && bytes[0] > 0xaf)
		ret = mipi_dsi_generic_write(dsi, data, len);
	else
		ret = mipi_dsi_dcs_write_buffer(dsi, data, len);
	if (ret < 0) {
		dev_err(ctx->dev, "nt37703 dsi write cmd=0x%02x failed: %zd\n",
			len > 0 ? bytes[0] : 0, ret);
		ctx->error = (int)ret;
	}
}

static void push_table(struct lcm *ctx, const struct lcm_setting_table *table,
		       unsigned int count)
{
	unsigned int i;

	for (i = 0; i < count; i++) {
		unsigned int cmd = table[i].cmd;

		if (cmd == REGFLAG_END_OF_TABLE)
			break;
		if (cmd == REGFLAG_DELAY) {
			msleep(table[i].count);
			continue;
		}
		if (table[i].count > sizeof(table[i].para_list) - 1)
			continue;

		{
			u8 buf[121];

			buf[0] = (u8)cmd;
			if (table[i].count)
				memcpy(&buf[1], table[i].para_list, table[i].count);
			lcm_dcs_write(ctx, buf, table[i].count + 1);
		}
	}
}

static const struct lcm_setting_table lcm_initialization_setting[] = {
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x00 } },
	{ 0x6f, 1, { 0x06 } },
	{ 0xb5, 1, { 0x29 } },
	{ 0x6f, 1, { 0x07 } },
	{ 0xb5, 4, { 0x2b, 0x23, 0x00, 0x32 } },
	{ 0x6f, 1, { 0x0c } },
	{ 0xb5, 4, { 0x2e, 0x1e, 0x00, 0x33 } },
	{ 0x6f, 1, { 0x11 } },
	{ 0xb5, 3, { 0x23, 0x23, 0x23 } },
	{ 0x6f, 1, { 0x11 } },
	{ 0xb2, 6, { 0x0f, 0x14, 0x5f, 0x29, 0x03, 0x05 } },
	{ 0xe4, 6, { 0x01, 0x3f, 0x03, 0xff, 0x00, 0x67 } },
	{ 0x6f, 1, { 0x0d } },
	{ 0xc0, 8, { 0x05, 0x10, 0x00, 0x1a, 0x00, 0x00, 0x00, 0x98 } },
	{ 0x6f, 1, { 0x67 } },
	{ 0xc0, 9, { 0x09, 0x80, 0x0c, 0x78, 0x13, 0x00, 0x00, 0x18, 0xf0 } },
	{ 0xb2, 1, { 0x09 } },
	{ 0x6f, 1, { 0x05 } },
	{ 0xb2, 2, { 0x10, 0x10 } },
	{ 0xff, 4, { 0xaa, 0x55, 0xa5, 0x80 } },
	{ 0x6f, 1, { 0x15 } },
	{ 0xf8, 2, { 0x01, 0xc1 } },
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x01 } },
	{ 0xcc, 1, { 0x00 } },
	{ 0x6f, 1, { 0x17 } },
	{ 0xea, 1, { 0x02 } },
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x04 } },
	{ 0x6f, 1, { 0x08 } },
	{ 0xb5, 1, { 0x04 } },
	{ 0x8d, 8, { 0x00, 0x00, 0x04, 0x37, 0x00, 0x00, 0x05, 0x9f } },
	{ 0xff, 4, { 0xaa, 0x55, 0xa5, 0x81 } },
	{ 0x6f, 1, { 0x3c } },
	{ 0xf5, 1, { 0x81 } },
	{ 0xff, 4, { 0xaa, 0x55, 0xa5, 0x80 } },
	{ 0x6f, 1, { 0x14 } },
	{ 0xf4, 1, { 0x40 } },
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x00 } },
	{ 0xb9, 3, { 0x00, 0x04, 0x38 } },
	{ 0xbd, 2, { 0x09, 0x60 } },
	{ 0x2a, 4, { 0x00, 0x00, 0x04, 0x37 } },
	{ 0x2b, 4, { 0x00, 0x00, 0x09, 0x5f } },
	{ 0x90, 2, { 0x03, 0x43 } },
	{ 0x91, 18, { 0x89, 0x28, 0x00, 0x14, 0xc2, 0x00, 0x02, 0x0e, 0x01,
		      0xe8, 0x00, 0x07, 0x05, 0x0e, 0x05, 0x16, 0x10, 0xf0 } },
	{ 0x93, 18, { 0x89, 0x28, 0x00, 0x14, 0xc2, 0x00, 0x02, 0x0e, 0x01,
		      0xe8, 0x00, 0x07, 0x05, 0x0e, 0x05, 0x16, 0x10, 0xf0 } },
	{ 0x95, 18, { 0x89, 0x28, 0x00, 0x14, 0xc2, 0x00, 0x02, 0x0e, 0x01,
		      0xe8, 0x00, 0x07, 0x05, 0x0e, 0x05, 0x16, 0x10, 0xf0 } },
	{ 0x97, 18, { 0x89, 0x28, 0x00, 0x14, 0xc2, 0x00, 0x02, 0x0e, 0x01,
		      0xe8, 0x00, 0x07, 0x05, 0x0e, 0x05, 0x16, 0x10, 0xf0 } },
	{ 0x53, 1, { 0x28 } },
	{ 0x8b, 1, { 0x80 } },
	{ 0x3b, 4, { 0x00, 0x0c, 0x00, 0x14 } },
	{ 0x35, 1, { 0x00 } },
	{ 0x51, 2, { 0x00, 0x00 } },
	{ 0x6f, 1, { 0x04 } },
	{ 0x51, 2, { 0x07, 0xff } },
	{ 0x2f, 1, { 0x00 } },
	{ 0x26, 1, { 0x00 } },
	{ 0x11, 0, { } },
	{ REGFLAG_DELAY, 120, { } },
	{ 0x29, 0, { } },
	{ REGFLAG_DELAY, 20, { } },
};

static const struct lcm_setting_table lcm_suspend_setting[] = {
	{ 0x28, 0, { } },
	{ REGFLAG_DELAY, 10, { } },
	{ 0x10, 0, { } },
	{ REGFLAG_DELAY, 100, { } },
};

static const struct lcm_setting_table aod_mode_enter_setting[] = {
	{ 0x8d, 8, { 0x00, 0x00, 0x04, 0x37, 0x00, 0x00, 0x05, 0x9f } },
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x01 } },
	{ 0x6f, 1, { 0x0b } },
	{ 0xea, 1, { 0x11 } },
	{ 0x39, 0, { } },
	{ REGFLAG_DELAY, 1, { } },
	{ 0x65, 1, { 0x01 } },
	{ REGFLAG_DELAY, 34, { } },
};

static const struct lcm_setting_table aod_mode_exit_setting[] = {
	{ 0xf0, 5, { 0x55, 0xaa, 0x52, 0x08, 0x00 } },
	{ 0x65, 1, { 0x00 } },
	{ REGFLAG_DELAY, 5, { } },
	{ 0x38, 0, { } },
};

static void nt37703_set_gpio(struct device *dev, const char *name, int value)
{
	struct gpio_desc *gpiod;

	gpiod = devm_gpiod_get(dev, name, GPIOD_OUT_HIGH);
	if (IS_ERR(gpiod)) {
		dev_err(dev, "nt37703: failed to get gpio %s: %ld\n",
			name, PTR_ERR(gpiod));
		return;
	}
	gpiod_set_value(gpiod, value);
	devm_gpiod_put(dev, gpiod);
}

static int panel_ext_reset(struct drm_panel *panel, int on)
{
	struct lcm *ctx = panel_to_lcm(panel);

	nt37703_set_gpio(ctx->dev, "dvdd", on);
	nt37703_set_gpio(ctx->dev, "vci", on);
	nt37703_set_gpio(ctx->dev, "reset", on);
	nt37703_set_gpio(ctx->dev, "avdd", on);
	return 0;
}

static int panel_ext_lcm_power_set(struct drm_panel *panel, int on)
{
	struct lcm *ctx = panel_to_lcm(panel);

	dev_info(ctx->dev, "nt37703: lcm_power_set(%d)\n", on);
	if (on) {
		if (g_lcm_unprepare_ktime) {
			s64 elapsed_ms = ktime_ms_delta(ktime_get_boottime(),
							g_lcm_unprepare_ktime);

			if (elapsed_ms >= 0 && elapsed_ms < 100)
				msleep(100 - (unsigned int)elapsed_ms);
		}
		nt37703_set_gpio(ctx->dev, "dvdd", 1);
		usleep_range(2000, 2200);
		nt37703_set_gpio(ctx->dev, "vci", 1);
		usleep_range(12000, 12500);
	} else {
		nt37703_set_gpio(ctx->dev, "avdd", 0);
		usleep_range(2000, 2200);
		nt37703_set_gpio(ctx->dev, "reset", 0);
		usleep_range(2000, 2200);
		nt37703_set_gpio(ctx->dev, "vci", 0);
		usleep_range(2000, 2200);
		nt37703_set_gpio(ctx->dev, "dvdd", 0);
		g_lcm_unprepare_ktime = ktime_get_boottime();
	}
	return 0;
}

static int lcm_unprepare(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	if (!ctx->prepared)
		return 0;

	dev_info(ctx->dev, "nt37703: lcm_unprepare\n");
	if (g_aod_enable) {
		push_table(ctx, aod_mode_exit_setting,
			   ARRAY_SIZE(aod_mode_exit_setting));
		msleep(70);
		g_aod_enable = false;
	}

	push_table(ctx, lcm_suspend_setting, ARRAY_SIZE(lcm_suspend_setting));
	ctx->error = 0;
	ctx->prepared = false;
	return 0;
}

static int lcm_prepare(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);
	bool restored_bl = false;
	int ret;

	if (ctx->prepared)
		return 0;

	dev_info(ctx->dev, "nt37703: lcm_prepare start\n");
	/* Reset sequence: high 5ms -> low 5ms -> high 15ms, then avdd high + 2ms */
	nt37703_set_gpio(ctx->dev, "reset", 1);
	usleep_range(5000, 5500);
	nt37703_set_gpio(ctx->dev, "reset", 0);
	usleep_range(5000, 5500);
	nt37703_set_gpio(ctx->dev, "reset", 1);
	msleep(15);

	nt37703_set_gpio(ctx->dev, "avdd", 1);
	msleep(2);

	push_table(ctx, lcm_initialization_setting,
		   ARRAY_SIZE(lcm_initialization_setting));

	if (ctx->error == 0 && g_recovery_boot && !g_recovery_bl_restored &&
	    g_last_bl_level > 0) {
		unsigned int level = g_last_bl_level;
		unsigned int mapped;

		if (level > 2047)
			level = 2047;
		if (level <= 1023)
			mapped = (level * 3197) / 1023;
		else
			mapped = 3197 + ((level - 1023) * 599) / 1023;

		bl_tb0[1] = (mapped >> 8) & 0x0f;
		bl_tb0[2] = mapped & 0xff;
		lcm_dcs_write(ctx, bl_tb0, ARRAY_SIZE(bl_tb0));
		g_recovery_bl_restored = true;
		restored_bl = true;
		dev_info(ctx->dev,
			 "nt37703: recovery re-init restored bl level=%u mapped=%u\n",
			 level, mapped);
	}

	ret = ctx->error;
	ctx->error = 0;
	if (restored_bl && ret == 0) {
		g_dim_enable = true;
		g_need_dim_enable = false;
	} else {
		g_dim_enable = false;
		g_need_dim_enable = true;
	}

	if (ret < 0)
		lcm_unprepare(panel);
	else
		ctx->prepared = true;

	dev_info(ctx->dev, "nt37703: lcm_prepare done ret=%d\n", ret);
	return ret;
}

static int lcm_enable(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	if (ctx->enabled)
		return 0;

	dev_info(ctx->dev, "nt37703: lcm_enable\n");
	if (ctx->backlight) {
		ctx->backlight->props.power = FB_BLANK_UNBLANK;
		backlight_update_status(ctx->backlight);
	}

	ctx->enabled = true;
	return 0;
}

static int lcm_disable(struct drm_panel *panel)
{
	struct lcm *ctx = panel_to_lcm(panel);

	if (!ctx->enabled)
		return 0;

	dev_info(ctx->dev, "nt37703: lcm_disable\n");
	if (ctx->backlight) {
		ctx->backlight->props.power = FB_BLANK_POWERDOWN;
		backlight_update_status(ctx->backlight);
	}

	ctx->enabled = false;
	return 0;
}

static const struct drm_display_mode switch_mode_120hz = {
	.clock = 339118,
	.hdisplay = FRAME_WIDTH,
	.hsync_start = FRAME_WIDTH + HFP,
	.hsync_end = FRAME_WIDTH + HFP + HSA,
	.htotal = FRAME_WIDTH + HFP + HSA + HBP,
	.vdisplay = FRAME_HEIGHT,
	.vsync_start = FRAME_HEIGHT + VFP_120HZ,
	.vsync_end = FRAME_HEIGHT + VFP_120HZ + VSA,
	.vtotal = FRAME_HEIGHT + VFP_120HZ + VSA + VBP,
};

static const struct drm_display_mode switch_mode_90hz = {
	.clock = 333819,
	.hdisplay = FRAME_WIDTH,
	.hsync_start = FRAME_WIDTH + HFP,
	.hsync_end = FRAME_WIDTH + HFP + HSA,
	.htotal = FRAME_WIDTH + HFP + HSA + HBP,
	.vdisplay = FRAME_HEIGHT,
	.vsync_start = FRAME_HEIGHT + VFP_90HZ,
	.vsync_end = FRAME_HEIGHT + VFP_90HZ + VSA,
	.vtotal = FRAME_HEIGHT + VFP_90HZ + VSA + VBP,
};

static const struct drm_display_mode switch_mode_60hz = {
	.clock = 339118,
	.hdisplay = FRAME_WIDTH,
	.hsync_start = FRAME_WIDTH + HFP,
	.hsync_end = FRAME_WIDTH + HFP + HSA,
	.htotal = FRAME_WIDTH + HFP + HSA + HBP,
	.vdisplay = FRAME_HEIGHT,
	.vsync_start = FRAME_HEIGHT + VFP_60HZ,
	.vsync_end = FRAME_HEIGHT + VFP_60HZ + VSA,
	.vtotal = FRAME_HEIGHT + VFP_60HZ + VSA + VBP,
};

#define NT37703_DSC_PARAMS { \
	.enable = 1, \
	.ver = 17, \
	.slice_mode = 1, \
	.rgb_swap = 0, \
	.dsc_cfg = 34, \
	.rct_on = 1, \
	.bit_per_channel = 8, \
	.dsc_line_buf_depth = 9, \
	.bp_enable = 1, \
	.bit_per_pixel = 128, \
	.pic_height = FRAME_HEIGHT, \
	.pic_width = FRAME_WIDTH, \
	.slice_height = 20, \
	.slice_width = 540, \
	.chunk_size = 540, \
	.xmit_delay = 512, \
	.dec_delay = 526, \
	.scale_value = 32, \
	.increment_interval = 488, \
	.decrement_interval = 7, \
	.line_bpg_offset = 12, \
	.nfl_bpg_offset = 1294, \
	.slice_bpg_offset = 1302, \
	.initial_offset = 6144, \
	.final_offset = 4336, \
	.flatness_minqp = 3, \
	.flatness_maxqp = 12, \
	.rc_model_size = 8192, \
	.rc_edge_factor = 6, \
	.rc_quant_incr_limit0 = 11, \
	.rc_quant_incr_limit1 = 11, \
	.rc_tgt_offset_hi = 3, \
	.rc_tgt_offset_lo = 3, \
}

static struct mtk_panel_params ext_params_120hz = {
	.pll_clk = 450,
	.data_rate = 900,
	.change_fps_by_vfp_send_cmd = 1,
	.cust_esd_check = 1,
	.esd_check_enable = 1,
	.lcm_esd_check_table[0] = {
		.cmd = 0x0a,
		.count = 1,
		.para_list[0] = 0x9c,
		.mask_list[0] = 0xdc,
	},
	.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
	.physical_width_um = PHYSICAL_WIDTH_UM,
	.physical_height_um = PHYSICAL_HEIGHT_UM,
	.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
	.lp_perline_en = 1,
	.dsc_params = NT37703_DSC_PARAMS,
	.dyn_fps = {
		.switch_en = 1,
		.vact_timing_fps = 120,
		.dfps_cmd_table[0] = { 0, 2, { 0x2f, 0x00 } },
	},
};

static struct mtk_panel_params ext_params_90hz = {
	.pll_clk = 450,
	.data_rate = 900,
	.change_fps_by_vfp_send_cmd = 1,
	.cust_esd_check = 1,
	.esd_check_enable = 1,
	.lcm_esd_check_table[0] = {
		.cmd = 0x0a,
		.count = 1,
		.para_list[0] = 0x9c,
		.mask_list[0] = 0xdc,
	},
	.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
	.physical_width_um = PHYSICAL_WIDTH_UM,
	.physical_height_um = PHYSICAL_HEIGHT_UM,
	.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
	.lp_perline_en = 1,
	.dsc_params = NT37703_DSC_PARAMS,
	.dyn_fps = {
		.switch_en = 1,
		.vact_timing_fps = 90,
		.dfps_cmd_table[0] = { 0, 2, { 0x2f, 0x01 } },
	},
};

static struct mtk_panel_params ext_params_60hz = {
	.pll_clk = 450,
	.data_rate = 900,
	.change_fps_by_vfp_send_cmd = 1,
	.cust_esd_check = 1,
	.esd_check_enable = 1,
	.lcm_esd_check_table[0] = {
		.cmd = 0x0a,
		.count = 1,
		.para_list[0] = 0x9c,
		.mask_list[0] = 0xdc,
	},
	.lcm_color_mode = MTK_DRM_COLOR_MODE_DISPLAY_P3,
	.physical_width_um = PHYSICAL_WIDTH_UM,
	.physical_height_um = PHYSICAL_HEIGHT_UM,
	.output_mode = MTK_PANEL_DSC_SINGLE_PORT,
	.lp_perline_en = 1,
	.dsc_params = NT37703_DSC_PARAMS,
	.dyn_fps = {
		.switch_en = 1,
		.vact_timing_fps = 60,
		.dfps_cmd_table[0] = { 0, 2, { 0x2f, 0x02 } },
	},
};

static int lcm_setbacklight_cmdq(void *dsi, dcs_write_gce cb, void *handle,
				 unsigned int level)
{
	unsigned int mapped;

	if (level > 2047)
		level = 2047;

	if (level > 0)
		g_last_bl_level = level;

	/* Piecewise linear curve extracted from stock nt37703.ko */
	if (level <= 1023)
		mapped = (level * 3197) / 1023;
	else
		mapped = 3197 + ((level - 1023) * 599) / 1023;

	bl_tb0[1] = (mapped >> 8) & 0x0f;
	bl_tb0[2] = mapped & 0xff;

	if (!cb)
		return -1;

	pr_info_ratelimited("nt37703: setbl level=%u mapped=%u bl=[0x%02x 0x%02x] need_dim=%d dim_en=%d\n",
			    level, mapped, bl_tb0[1] & 0xff, bl_tb0[2] & 0xff,
			    g_need_dim_enable, g_dim_enable);

	/* Match stock nt37703.ko: skip dimming on first post-prepare write,
	 * then enable bl_frc (0x8b 0x80) followed by bl_dim (0x53 0x28).
	 */
	if (!g_dim_enable && !g_need_dim_enable) {
		cb(dsi, handle, bl_frc, ARRAY_SIZE(bl_frc));
		cb(dsi, handle, bl_dim, ARRAY_SIZE(bl_dim));
		g_dim_enable = true;
	}

	cb(dsi, handle, bl_tb0, ARRAY_SIZE(bl_tb0));
	g_need_dim_enable = false;
	return 0;
}

static int panel_set_aod_light_mode(void *dsi, dcs_write_gce cb, void *handle,
				    unsigned int mode)
{
	if (!cb)
		return -1;

	if (mode == 0) {
		bl_tb0[1] = 0x06;
		bl_tb0[2] = 0x26;
	} else {
		bl_tb0[1] = 0x01;
		bl_tb0[2] = 0x90;
	}
	cb(dsi, handle, bl_tb0, ARRAY_SIZE(bl_tb0));
	return 0;
}

static struct drm_display_mode *get_mode_by_id(struct drm_connector *connector,
					       unsigned int mode)
{
	struct drm_display_mode *m;
	unsigned int i = 0;

	list_for_each_entry(m, &connector->modes, head) {
		if (i == mode)
			return m;
		i++;
	}
	return NULL;
}

static int mtk_panel_ext_param_set(struct drm_panel *panel,
				   struct drm_connector *connector,
				   unsigned int mode)
{
	struct mtk_panel_ext *ext = find_panel_ext(panel);
	struct drm_display_mode *m = get_mode_by_id(connector, mode);
	int vrefresh;

	if (!ext || !m)
		return -EINVAL;

	vrefresh = drm_mode_vrefresh(m);
	if (vrefresh == 120) {
		ext->params = &ext_params_120hz;
		g_lcm_fresh_mode = 120;
	} else if (vrefresh == 90) {
		ext->params = &ext_params_90hz;
		g_lcm_fresh_mode = 90;
	} else if (vrefresh == 60) {
		ext->params = &ext_params_60hz;
		g_lcm_fresh_mode = 60;
	} else {
		return -EINVAL;
	}

	return 0;
}

static unsigned long panel_doze_get_mode_flags(struct drm_panel *panel,
					       int doze_en)
{
	return doze_en ? (MIPI_DSI_MODE_NO_EOT_PACKET |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS |
			  MIPI_DSI_MODE_LPM)
		       : NT37703_MODE_FLAGS;
}

static int panel_doze_enable(struct drm_panel *panel, void *dsi,
			     dcs_write_gce cb, void *handle)
{
	unsigned int i;

	if (!cb)
		return -1;

	for (i = 0; i < ARRAY_SIZE(aod_mode_enter_setting); i++) {
		unsigned int cmd = aod_mode_enter_setting[i].cmd;

		if (cmd == REGFLAG_DELAY) {
			msleep(aod_mode_enter_setting[i].count);
			continue;
		}
		if (cmd == REGFLAG_END_OF_TABLE)
			break;
		{
			u8 buf[121];

			buf[0] = (u8)cmd;
			memcpy(&buf[1], aod_mode_enter_setting[i].para_list,
			       aod_mode_enter_setting[i].count);
			cb(dsi, handle, buf,
			   aod_mode_enter_setting[i].count + 1);
		}
	}
	g_aod_enable = true;
	return 0;
}

static int panel_doze_disable(struct drm_panel *panel, void *dsi,
			      dcs_write_gce cb, void *handle)
{
	unsigned int i;

	if (!cb)
		return -1;

	for (i = 0; i < ARRAY_SIZE(aod_mode_exit_setting); i++) {
		unsigned int cmd = aod_mode_exit_setting[i].cmd;

		if (cmd == REGFLAG_DELAY) {
			msleep(aod_mode_exit_setting[i].count);
			continue;
		}
		if (cmd == REGFLAG_END_OF_TABLE)
			break;
		{
			u8 buf[121];

			buf[0] = (u8)cmd;
			memcpy(&buf[1], aod_mode_exit_setting[i].para_list,
			       aod_mode_exit_setting[i].count);
			cb(dsi, handle, buf,
			   aod_mode_exit_setting[i].count + 1);
		}
	}
	g_aod_enable = false;
	return 0;
}

static int panel_ata_check(struct drm_panel *panel)
{
	return 1;
}

static struct mtk_panel_funcs ext_funcs = {
	.reset = panel_ext_reset,
	.lcm_power_set = panel_ext_lcm_power_set,
	.set_backlight_cmdq = lcm_setbacklight_cmdq,
	.set_aod_light_mode = panel_set_aod_light_mode,
	.ext_param_set = mtk_panel_ext_param_set,
	.ata_check = panel_ata_check,
	.doze_get_mode_flags = panel_doze_get_mode_flags,
	.doze_enable = panel_doze_enable,
	.doze_disable = panel_doze_disable,
};

static int lcm_get_modes(struct drm_panel *panel,
			 struct drm_connector *connector)
{
	struct drm_display_mode *mode_120, *mode_90, *mode_60;

	mode_120 = drm_mode_duplicate(connector->dev, &switch_mode_120hz);
	if (!mode_120)
		return -ENOMEM;
	drm_mode_set_name(mode_120);
	mode_120->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
	drm_mode_probed_add(connector, mode_120);

	mode_90 = drm_mode_duplicate(connector->dev, &switch_mode_90hz);
	if (!mode_90)
		return -ENOMEM;
	drm_mode_set_name(mode_90);
	mode_90->type = DRM_MODE_TYPE_DRIVER;
	drm_mode_probed_add(connector, mode_90);

	mode_60 = drm_mode_duplicate(connector->dev, &switch_mode_60hz);
	if (!mode_60)
		return -ENOMEM;
	drm_mode_set_name(mode_60);
	mode_60->type = DRM_MODE_TYPE_DRIVER;
	drm_mode_probed_add(connector, mode_60);

	connector->display_info.width_mm = 70;
	connector->display_info.height_mm = 155;
	return 3;
}

static const struct drm_panel_funcs lcm_drm_funcs = {
	.disable = lcm_disable,
	.unprepare = lcm_unprepare,
	.prepare = lcm_prepare,
	.enable = lcm_enable,
	.get_modes = lcm_get_modes,
};

static int lcm_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct device_node *backlight;
	struct lcm *ctx;
	int ret;

	ctx = devm_kzalloc(dev, sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	mipi_dsi_set_drvdata(dsi, ctx);
	ctx->dev = dev;
	dsi->lanes = 4;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = NT37703_MODE_FLAGS;

	backlight = of_parse_phandle(dev->of_node, "backlight", 0);
	if (backlight) {
		ctx->backlight = of_find_backlight_by_node(backlight);
		of_node_put(backlight);
		if (!ctx->backlight)
			return -EPROBE_DEFER;
	}

	/* Verify required panel GPIOs exist and release immediately (matching stock) */
	ctx->dvdd_gpio = devm_gpiod_get(dev, "dvdd", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->dvdd_gpio)) {
		dev_err(dev, "nt37703: cannot get dvdd gpio: %ld\n",
			PTR_ERR(ctx->dvdd_gpio));
		return PTR_ERR(ctx->dvdd_gpio);
	}
	devm_gpiod_put(dev, ctx->dvdd_gpio);

	ctx->vci_gpio = devm_gpiod_get(dev, "vci", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->vci_gpio)) {
		dev_err(dev, "nt37703: cannot get vci gpio: %ld\n",
			PTR_ERR(ctx->vci_gpio));
		return PTR_ERR(ctx->vci_gpio);
	}
	devm_gpiod_put(dev, ctx->vci_gpio);

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio)) {
		dev_err(dev, "nt37703: cannot get reset gpio: %ld\n",
			PTR_ERR(ctx->reset_gpio));
		return PTR_ERR(ctx->reset_gpio);
	}
	devm_gpiod_put(dev, ctx->reset_gpio);

	ctx->avdd_gpio = devm_gpiod_get(dev, "avdd", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->avdd_gpio)) {
		dev_err(dev, "nt37703: cannot get avdd gpio: %ld\n",
			PTR_ERR(ctx->avdd_gpio));
		return PTR_ERR(ctx->avdd_gpio);
	}
	devm_gpiod_put(dev, ctx->avdd_gpio);

	ctx->prepared = true;
	ctx->enabled = true;

	{
		struct device_node *chosen = of_find_node_by_path("/chosen");
		int atag_len = 0;
		const u32 *atag = chosen ?
			of_get_property(chosen, "atag,boot", &atag_len) : NULL;

		if (atag && atag_len >= (int)(3 * sizeof(u32)) && atag[2] == 2)
			g_recovery_boot = true;
		if (chosen)
			of_node_put(chosen);
	}

	drm_panel_init(&ctx->panel, dev, &lcm_drm_funcs,
		       DRM_MODE_CONNECTOR_DSI);
	drm_panel_add(&ctx->panel);

	ret = mipi_dsi_attach(dsi);
	if (ret < 0) {
		drm_panel_remove(&ctx->panel);
		return ret;
	}

	mtk_panel_ext_create(dev, &ext_params_120hz, &ext_funcs, &ctx->panel);
	dev_info(dev, "nt37703 AMOLED 120Hz panel probed\n");
	return 0;
}

static void lcm_remove(struct mipi_dsi_device *dsi)
{
	struct lcm *ctx = mipi_dsi_get_drvdata(dsi);

	mipi_dsi_detach(dsi);
	drm_panel_remove(&ctx->panel);
}

static void lcm_shutdown(struct mipi_dsi_device *dsi)
{
	struct lcm *ctx = mipi_dsi_get_drvdata(dsi);

	/* Match stock nt37703.ko: only power down backlight on shutdown;
	 * do not double-call lcm_unprepare()/lcm_power_set(0) after
	 * mtk_drm_shutdown() right before warm reboot to recovery.
	 */
	lcm_disable(&ctx->panel);
}

static const struct of_device_id lcm_of_match[] = {
	{ .compatible = "nt37703,fhdp,dsi,vdo,tm,panda,x678b", },
	{ }
};
MODULE_DEVICE_TABLE(of, lcm_of_match);

static struct mipi_dsi_driver lcm_driver = {
	.probe = lcm_probe,
	.remove = lcm_remove,
	.shutdown = lcm_shutdown,
	.driver = {
		.name = "nt37703_fhdp_dsi_vdo_tm_panda_120hz_x678b",
		.of_match_table = lcm_of_match,
	},
};

module_mipi_dsi_driver(lcm_driver);

MODULE_AUTHOR("long.chen <long.chen@transsion.com> / ported for X678B 6.12");
MODULE_DESCRIPTION("NT37703 VDO 120HZ AMOLED Panel Driver");
MODULE_LICENSE("GPL v2");
