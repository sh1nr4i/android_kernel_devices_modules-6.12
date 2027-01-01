# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2026 xtrbasement
# MT6789 (X6837) out-of-tree kernel modules Kbuild
DM ?= $(src)
KS ?= $(srctree)

ccflags-y += -idirafter $(KS)/drivers/pinctrl \
             -I$(DM)/include -I$(DM)/drivers/clk/mediatek -I$(DM)/drivers/pinctrl/mediatek \
             -I$(DM)/drivers/soc/mediatek -I$(DM)/drivers/misc/mediatek/include \
             -I$(DM)/drivers/misc/mediatek/include/mt-plat \
             -I$(DM)/drivers/misc/mediatek/include/spm \
             -I$(DM)/drivers/misc/mediatek/usb/usb20 \
             -I$(DM)/drivers/misc/mediatek/usb/usb20/musb_main \
             -I$(KS)/drivers/usb/core -I$(KS)/drivers/usb/gadget \
             -I$(KS)/drivers/usb/gadget/function \
             -I$(DM)/drivers/ufs -I$(DM)/drivers/ufs/vendor \
             -I$(KS)/drivers/ufs -I$(KS)/drivers/ufs/core -I$(KS)/drivers/ufs/host \
             -I$(KS)/drivers/mmc/host \
             -I$(KS)/drivers/regulator \
             -DCONFIG_DEVICE_MODULES_EINT_MTK=1 \
             -DCONFIG_DEVICE_MODULES_PHY_MTK_TPHY=1 \
             -DCONFIG_NOP_USB_XCEIV_MODULE=1 \
             -DCONFIG_MTK_MUSB_QMU_SUPPORT=1 \
             -DCONFIG_MTK_MUSB_DUAL_ROLE=1 \
             -DCONFIG_USB_MTK_HDRC=1 \
             -DCONFIG_USB_MTK_OTG=1 \
             -DCONFIG_MTK_MUSB_DRV_36BIT=1 \
             -DCONFIG_MTK_MUSB_QMU_PURE_ZLP_SUPPORT=1 \
             -DCONFIG_MTK_CMDQ_MBOX_EXT=1 \
             -DCONFIG_DEVICE_MODULES_MTK_SMI=1 \
             -DCONFIG_DEVICE_MODULES_MTK_IOMMU=1 \
             -DIOMMU_BRING_UP=0 \
             -DCONFIG_MTK_TINYSYS_SSPM_SUPPORT=1 \
             -DCONFIG_MTK_DVFSRC=1 \
             -Wno-unused-function -Wno-unused-variable -Wno-implicit-fallthrough

subdir-ccflags-y := $(ccflags-y)
NOSTDINC_FLAGS += -I$(DM)/include -I$(KS)/drivers/pinctrl

# 1. MT6789 Clocks
obj-m += clk-common.o
clk-common-y := drivers/clk/mediatek/clk-mtk.o \
                drivers/clk/mediatek/clk-pll.o \
                drivers/clk/mediatek/clk-gate.o \
                drivers/clk/mediatek/clk-mux.o \
                drivers/clk/mediatek/clkchk.o \
                drivers/clk/mediatek/clk-fmeter.o \
                drivers/clk/mediatek/mtk-pd-chk.o

obj-m += clk-mt6789.o
clk-mt6789-y := drivers/clk/mediatek/clk-mt6789.o

obj-m += clk-fmeter-mt6789.o
clk-fmeter-mt6789-y := drivers/clk/mediatek/clk-fmeter-mt6789.o

obj-m += clk-mt6789-bus.o
clk-mt6789-bus-y := drivers/clk/mediatek/clk-mt6789-bus.o

obj-m += clk-mt6789-i2c.o
clk-mt6789-i2c-y := drivers/clk/mediatek/clk-mt6789-i2c.o

obj-m += clk-mt6789-impen.o
clk-mt6789-impen-y := drivers/clk/mediatek/clk-mt6789-impen.o

obj-m += clk-mt6789-mmsys.o
clk-mt6789-mmsys-y := drivers/clk/mediatek/clk-mt6789-mmsys.o

obj-m += clk-mt6789-audiosys.o
clk-mt6789-audiosys-y := drivers/clk/mediatek/clk-mt6789-audiosys.o

obj-m += clk-mt6789-cam.o
clk-mt6789-cam-y := drivers/clk/mediatek/clk-mt6789-cam.o

obj-m += clk-mt6789-disp_dsc.o
clk-mt6789-disp_dsc-y := drivers/clk/mediatek/clk-mt6789-disp_dsc.o

obj-m += clk-mt6789-img.o
clk-mt6789-img-y := drivers/clk/mediatek/clk-mt6789-img.o

obj-m += clk-mt6789-mfgcfg.o
clk-mt6789-mfgcfg-y := drivers/clk/mediatek/clk-mt6789-mfgcfg.o

obj-m += clk-mt6789-vcodec.o
clk-mt6789-vcodec-y := drivers/clk/mediatek/clk-mt6789-vcodec.o

# 2. MT6789 Pinctrl
obj-m += pinctrl-mtk-v2.o
pinctrl-mtk-v2-y := drivers/pinctrl/mediatek/mtk-eint.o \
                    drivers/pinctrl/mediatek/pinctrl-mtk-common-v2.o \
                    drivers/pinctrl/mediatek/pinctrl-paris.o

obj-m += pinctrl-mt6789.o
pinctrl-mt6789-y := drivers/pinctrl/mediatek/pinctrl-mt6789.o

# 3. MT6789 SCPSYS Power Domains
obj-m += mtk-scpsys.o
mtk-scpsys-y := drivers/soc/mediatek/mtk-scpsys.o

obj-m += mtk-scpsys-mt6789.o
mtk-scpsys-mt6789-y := drivers/soc/mediatek/mtk-scpsys-mt6789.o

# 4. MT6789 MUSB (USB Gadget for Recovery ADB)
obj-m += musb_hdrc.o
musb_hdrc-y := drivers/misc/mediatek/usb/usb20/musb_core.o \
               drivers/misc/mediatek/usb/usb20/musb_virthub.o \
               drivers/misc/mediatek/usb/usb20/musb_host.o \
               drivers/misc/mediatek/usb/usb20/musb_gadget_ep0.o \
               drivers/misc/mediatek/usb/usb20/musb_gadget.o \
               drivers/misc/mediatek/usb/usb20/musb_trace.o \
               drivers/misc/mediatek/usb/usb20/musbhsdma.o \
               drivers/misc/mediatek/usb/usb20/usb20_host.o \
               drivers/misc/mediatek/usb/usb20/musb_dr.o \
               drivers/misc/mediatek/usb/usb20/musb_debugfs.o \
               drivers/misc/mediatek/usb/usb20/mtk_qmu.o \
               drivers/misc/mediatek/usb/usb20/musb_qmu.o
CFLAGS_drivers/misc/mediatek/usb/usb20/musb_core.o += -DCONFIG_MTK_USB_TYPEC=1
CFLAGS_drivers/misc/mediatek/usb/usb20/usb20_host.o += -DCONFIG_MTK_USB_TYPEC=1

obj-m += musb_main.o
musb_main-y := drivers/misc/mediatek/usb/usb20/musb_main/musb.o

# 5. MT6789 USB/UFS PHY, PMIC Wrap, Watchdog, I2C, SPI, Reset
obj-m += reset-ti-syscon.o
reset-ti-syscon-y := drivers/reset/reset-ti-syscon.o

obj-m += phy-generic.o
phy-generic-y := drivers/usb/phy/phy-generic.o

obj-m += phy-mtk-tphy.o
phy-mtk-tphy-y := drivers/phy/mediatek/phy-mtk-tphy.o

obj-m += phy-mtk-ufs.o
phy-mtk-ufs-y := drivers/phy/mediatek/phy-mtk-ufs.o

obj-m += mtk-pmic-wrap.o
mtk-pmic-wrap-y := drivers/soc/mediatek/mtk-pmic-wrap.o

obj-m += mtk_wdt.o
mtk_wdt-y := drivers/watchdog/mtk_wdt.o

# 6. MT6789 SPI (Touchscreen) + PMIC MT6366/MT6358 (UFS + Regulators)
obj-m += spi-mt65xx.o
spi-mt65xx-y := drivers/spi/spi-mt65xx.o

obj-m += mt6397.o
mt6397-y := drivers/mfd/mt6397-core.o \
            drivers/mfd/mt6397-irq.o \
            drivers/mfd/mt6358-irq.o

obj-m += mt6358-regulator.o
mt6358-regulator-y := drivers/regulator/mt6358-regulator.o

obj-m += mtk_disp_notify.o
mtk_disp_notify-y := drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_notify.o

# 7. Physical Power & Volume Keys (for OrangeFox wake + screenshot)
obj-m += mtk-pmic-keys.o
mtk-pmic-keys-y := drivers/input/keyboard/mtk-pmic-keys.o

obj-m += mtk-kpd.o
mtk-kpd-y := drivers/input/keyboard/mtk-kpd.o

# 7b. RTC (Clock) + PMIC AUXADC + PMIC EFUSE (Battery Voltage/Temp) + I2C
obj-m += rtc-mt6397.o
rtc-mt6397-y := drivers/rtc/rtc-mt6397.o

obj-m += mt635x-efuse.o
mt635x-efuse-y := drivers/nvmem/mt635x-efuse.o

obj-m += mtk-devinfo.o
mtk-devinfo-y := drivers/nvmem/mtk-devinfo.o

obj-m += mt635x-auxadc.o
mt635x-auxadc-y := drivers/iio/adc/mt635x-auxadc.o

obj-m += mt6577_auxadc.o
mt6577_auxadc-y := drivers/iio/adc/mt6577_auxadc.o
CFLAGS_drivers/iio/adc/mt6577_auxadc.o := -DCONFIG_MTK_DEVINFO=1

ccflags-y += -I$(KS)/drivers/thermal
obj-m += thermal-generic-adc.o
thermal-generic-adc-y := drivers/thermal/thermal-generic-adc.o

obj-m += soc_temp_lvts.o
soc_temp_lvts-y := drivers/thermal/mediatek/soc_temp_lvts.o

obj-m += i2c-mt65xx.o
i2c-mt65xx-y := drivers/i2c/busses/i2c-mt65xx.o

# 7c. Display PWM + MTK PWM Backlight (0..4095) + MicroSD (11240000.mmc)
obj-m += pwm-mtk-disp.o
pwm-mtk-disp-y := drivers/pwm/pwm-mtk-disp.o

obj-m += leds-mtk.o
leds-mtk-y := drivers/leds/leds-mtk.o

obj-m += leds-mtk-pwm.o
leds-mtk-pwm-y := drivers/leds/leds-mtk-pwm.o

obj-m += mtk-sd.o
mtk-sd-y := drivers/mmc/host/mtk-sd.o

# 7d. Android Display Infrastructure: DMA-BUF System Heap + SMI + IOMMU + CMDQ GCE
ccflags-y += -I$(DM)/drivers/dma-buf/heaps \
             -I$(DM)/drivers/iommu \
             -I$(DM)/drivers/iommu/arm/arm-smmu-v3 \
             -I$(DM)/drivers/misc/mediatek/iommu \
             -I$(DM)/drivers/misc/mediatek/smi \
             -I$(DM)/drivers/misc/mediatek/mminfra \
             -I$(DM)/drivers/misc/mediatek/mmp \
             -I$(DM)/drivers/misc/mediatek/cmdq/mailbox \
             -I$(DM)/drivers/misc/mediatek/vcp/include \
             -I$(DM)/drivers/misc/mediatek/vcp/rv_v2 \
             -I$(DM)/drivers/misc/mediatek/geniezone

obj-m += mtk-dbg-stubs.o
mtk-dbg-stubs-y := x6837_mtk_dbg_stubs.o

obj-m += mtk-dvfsrc.o
mtk-dvfsrc-y := drivers/soc/mediatek/mtk-dvfsrc.o

obj-m += mtk-dvfsrc-regulator.o
mtk-dvfsrc-regulator-y := drivers/regulator/mtk-dvfsrc-regulator.o

obj-m += system_heap.o
system_heap-y := drivers/dma-buf/heaps/mtk-deferred-free-helper.o \
                 drivers/dma-buf/heaps/mtk_cache_pool.o \
                 drivers/dma-buf/heaps/mtk_dmabuf_monitor.o \
                 drivers/dma-buf/heaps/mtk_page_pool.o \
                 drivers/dma-buf/heaps/mtk_system_heap.o

obj-m += mtk-smi.o
mtk-smi-y := drivers/memory/mtk-smi.o

obj-m += mtk_iommu.o
mtk_iommu-y := drivers/iommu/mtk_iommu.o

obj-m += mtk-cmdq-drv-ext.o
mtk-cmdq-drv-ext-y := drivers/misc/mediatek/cmdq/mailbox/mtk-cmdq-mailbox-ext.o \
                      drivers/misc/mediatek/cmdq/mailbox/mtk-cmdq-helper-ext.o \
                      drivers/misc/mediatek/cmdq/mailbox/cmdq-util.o

obj-m += cmdq-platform-mt6789.o
cmdq-platform-mt6789-y := drivers/misc/mediatek/cmdq/mailbox/cmdq-platform-mt6789.o

# 7e. MTK DRM v2 (MT6789 Display Engine: /dev/dri/card0)
ccflags-y += -I$(DM)/drivers/gpu/drm/mediatek/mediatek_v2 \
             -I$(DM)/drivers/gpu/drm/mediatek/mml \
             -I$(DM)/drivers/gpu/drm/mediatek/dpc \
             -I$(DM)/drivers/misc/mediatek/dramc/mt6789 \
             -I$(DM)/drivers/misc/mediatek/spi_slave_drv \
             -I$(DM)/drivers/misc/mediatek/cmdq/bridge \
             -I$(DM)/drivers/misc/mediatek/cmdq \
             -I$(DM)/drivers/misc/mediatek/clkbuf/src \
             -I$(DM)/drivers/misc/mediatek/base/power/include \
             -I$(DM)/drivers/misc/mediatek/mmdvfs \
             -I$(DM)/drivers/misc/mediatek/pmic \
             -I$(DM)/drivers/devfreq \
             -I$(KS)/drivers/gpu/drm \
             -I$(KS)/drivers/gpu/drm/display \
             -I$(KS)/drivers/gpu/drm/mediatek \
             -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
             -I$(DM)/drivers/interconnect/mediatek \
             -I$(DM)/sound/soc/mediatek/common \
             -I$(DM)/drivers/misc/mediatek/slbc \
             -I$(DM)/drivers/misc/mediatek/scp/include \
             -I$(DM)/drivers/misc/mediatek/tinysys_scmi \
             -I$(DM)/drivers/misc/mediatek/extcon \
             -DCONFIG_LEDS_MTK=1 \
             -DCONFIG_LEDS_MTK_MODULE=1 \
             -DDRM_PARTIAL_UPDATE=1 \
             -DDRM_RETRIGGER_ENABLE=1 \
             -DDISP_MDP_COLOR_ON=1 \
             -DDISP_STASH_ENABLE=1 \
             -Wno-dangling-else -Wno-unused-label -Wno-uninitialized \
             -Wno-shift-op-parentheses -Wno-format -Wno-missing-braces \
             -Wno-macro-redefined -Wno-frame-larger-than -Wno-switch \
             -Wno-misleading-indentation -Wno-int-conversion -Wno-visibility \
             -Wno-c23-extensions -Wno-implicit-function-declaration \
             -Wno-compare-distinct-pointer-types -Wno-logical-op-parentheses

obj-m += mtk_sync.o
mtk_sync-y := drivers/gpu/drm/mediatek/mediatek_v2/mtk_sync.o

obj-m += mtk_panel_ext.o
mtk_panel_ext-y := drivers/gpu/drm/mediatek/mediatek_v2/mtk_panel_ext.o

# 7f. MT6789 GPU Platform (HAL + GPUFREQ v2_legacy)
ccflags-y += -I$(DM)/drivers/gpu/mediatek \
             -I$(DM)/drivers/gpu/mediatek/mt-plat \
             -I$(DM)/drivers/gpu/mediatek/gpufreq \
             -I$(DM)/drivers/gpu/mediatek/gpufreq/v2_legacy/include \
             -I$(DM)/drivers/gpu/mediatek/gpufreq/v2/include \
             -I$(DM)/drivers/gpu/mediatek/ged/include \
             -I$(DM)/drivers/gpu/mediatek/gpu_bm \
             -I$(DM)/drivers/gpu/mediatek/gpueb/include \
             -I$(DM)/drivers/thermal/mediatek \
             -I$(DM)/drivers/misc/mediatek/sspm/v3 \
             -I$(DM)/drivers/misc/mediatek/power_throttling \
             -I$(DM)/drivers/misc/mediatek/pbm \
             -I$(DM)/drivers/misc/mediatek/aee/aed \
             -DCONFIG_MTK_GPUFREQ_V2=1 \
             -DCONFIG_MTK_GPU_SUPPORT=1 \
             -DCONFIG_MTK_GPU_COMMON_DVFS_SUPPORT=1 \
             -DMTK_GPUFREQ_V2=1 \
             -DMTK_GED_KPI=1 \
             -DMTK_GPU_DVFS=1 \
             -DGED_DVFS_DEBUG_BUF=1 \
             -DCONFIG_MTK_GPU_APO_SUPPORT=1 \
             -I$(DM)/drivers/gpu/mediatek/ged/include/platform \
             -I$(DM)/drivers/gpu/mediatek/hal \
             -I$(DM)/drivers/gpu/mediatek/gpufreq/v1/include \
             -I$(DM)/drivers/gpu/mediatek/gpueb \
             -I$(DM)/drivers/misc/mediatek/sspm \
             -I$(DM)/drivers/misc/mediatek/sspm/v2 \
             -I$(DM)/drivers/misc/mediatek/qos \
             -I$(DM)/drivers/misc/mediatek/performance/fpsgo_v3

obj-m += mtk_gpu_hal.o
mtk_gpu_hal-y := drivers/gpu/mediatek/hal/mtk_gpu_utility.o

obj-m += mtk_gpufreq_wrapper_legacy.o
mtk_gpufreq_wrapper_legacy-y := \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_v2_legacy.o \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_history_legacy.o \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_debug_legacy.o

obj-m += mtk_gpufreq_mt6789.o
mtk_gpufreq_mt6789-y := \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_mt6789.o \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpuppm_legacy.o \
    drivers/gpu/mediatek/gpufreq/v2_legacy/gpufreq_history_mt6789.o

obj-m += ged.o
ged-y := \
    drivers/gpu/mediatek/ged/src/ged.o \
    drivers/gpu/mediatek/ged/src/ged_base.o \
    drivers/gpu/mediatek/ged/src/ged_main.o \
    drivers/gpu/mediatek/ged/src/ged_sysfs.o \
    drivers/gpu/mediatek/ged/src/ged_hal.o \
    drivers/gpu/mediatek/ged/src/ged_log.o \
    drivers/gpu/mediatek/ged/src/ged_bridge.o \
    drivers/gpu/mediatek/ged/src/ged_monitor_3D_fence.o \
    drivers/gpu/mediatek/ged/src/ged_notify_sw_vsync.o \
    drivers/gpu/mediatek/ged/src/ged_hashtable.o \
    drivers/gpu/mediatek/ged/src/ged_thread.o \
    drivers/gpu/mediatek/ged/src/ged_ge.o \
    drivers/gpu/mediatek/ged/src/ged_dvfs.o \
    drivers/gpu/mediatek/ged/src/ged_gpu_tuner.o \
    drivers/gpu/mediatek/ged/src/ged_kpi.o \
    drivers/gpu/mediatek/ged/src/ged_eb.o \
    drivers/gpu/mediatek/ged/src/ged_gpu_bm.o \
    drivers/gpu/mediatek/ged/src/ged_gpu_slc.o \
    drivers/gpu/mediatek/ged/src/ged_mali_event.o \
    drivers/gpu/mediatek/ged/src/ged_gpu_memsys.o \
    drivers/gpu/mediatek/ged/src/ged_gpufreq_v2.o \
    drivers/gpu/mediatek/ged/src/ged_dcs.o \
    drivers/gpu/mediatek/ged/src/ged_debugFS.o \
    drivers/gpu/mediatek/ged/src/ged_sync.o
$(foreach obj,$(ged-y),$(eval CFLAGS_$(obj) += -DCONFIG_MTK_GPU_LEGACY=1))

obj-m += mediatek-drm.o
mediatek-drm-y := \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_drv.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_tdshp.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_color.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_ccorr.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_c3d.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_gamma.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_aal.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dither.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_chist.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_ovl.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_rdma.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_mdp_rdma.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_rsz.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_mdp_rsz.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_wdma.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_crtc.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_ddp.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_ddp_addon.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_ddp_comp.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_fb.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_gem.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_plane.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dsi.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_mipi_tx.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_writeback.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_fence.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_session.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dump.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_debug.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_layering_rule.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_layering_rule_base.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_rect.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_mmp.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_trace.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_helper.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_lowpower.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_postmask.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_assert.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_fbconsole.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_recovery.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_pmqos.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dsc.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_cm.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_spr.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_postalign.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_oddmr/mtk_disp_oddmr_parse_data.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_oddmr/mtk_disp_oddmr.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_arr.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_merge.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dmdp_aal.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_fbconfig_kdebug.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_y2r0.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dlo_async.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dli_async.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_inlinerotate.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_mmlsys_bypass_mode.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_lease.o \
    drivers/gpu/drm/mediatek/mediatek_v2/platform/mtk_drm_6835.o \
    drivers/gpu/drm/mediatek/mediatek_v2/platform/mtk_drm_6789.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_pq_helper.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_vidle.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_r2y0.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_ovl_exdma.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_ovl_blender.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_ovl_outproc.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_vdisp_ao.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dp_intf.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dp.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dp_hal.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dp_debug.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_bdg.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_bwm.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dbi_count.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_relay.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dvo.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_dsi_lpc.o \
    drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_dbgtp.o
CFLAGS_drivers/gpu/drm/mediatek/mediatek_v2/mtk_layering_rule.o += -DCONFIG_INTERCONNECT_MTK_MMQOS_COMMON=1
CFLAGS_drivers/gpu/drm/mediatek/mediatek_v2/mtk_disp_pmqos.o += -DCONFIG_INTERCONNECT_MTK_MMQOS_COMMON=1
CFLAGS_drivers/gpu/drm/mediatek/mediatek_v2/mtk_drm_crtc.o += -DCONFIG_INTERCONNECT_MTK_MMQOS_COMMON=1

# 8. Trustonic MobiCore TEE (510a) for /data FBE Decryption & Keymaster
ccflags-y += -DNDEBUG -I$(DM)/drivers/tee/gud/510/MobiCoreDriver -I$(DM)/drivers/tee/gud/510/MobiCoreDriver/public -DCONFIG_TRUSTONIC_TEE_SUPPORT=1 -DCONFIG_TRUSTONIC_TEE_VERSION=\"510\"
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/nq.o := -fno-sanitize=bounds
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/mcp.o := -fno-sanitize=bounds
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/session.o := -fno-sanitize=bounds
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/user.o := -fno-sanitize=bounds
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/admin.o := -fno-sanitize=bounds
CFLAGS_drivers/tee/gud/510/MobiCoreDriver/client.o := -fno-sanitize=bounds
obj-m += mcDrvModule.o
mcDrvModule-y := \
    drivers/tee/gud/510/MobiCoreDriver/admin.o \
    drivers/tee/gud/510/MobiCoreDriver/client.o \
    drivers/tee/gud/510/MobiCoreDriver/clientlib.o \
    drivers/tee/gud/510/MobiCoreDriver/clock.o \
    drivers/tee/gud/510/MobiCoreDriver/fastcall.o \
    drivers/tee/gud/510/MobiCoreDriver/iwp.o \
    drivers/tee/gud/510/MobiCoreDriver/logging.o \
    drivers/tee/gud/510/MobiCoreDriver/main.o \
    drivers/tee/gud/510/MobiCoreDriver/mcp.o \
    drivers/tee/gud/510/MobiCoreDriver/mmu.o \
    drivers/tee/gud/510/MobiCoreDriver/nq.o \
    drivers/tee/gud/510/MobiCoreDriver/protocol.o \
    drivers/tee/gud/510/MobiCoreDriver/protocol_be.o \
    drivers/tee/gud/510/MobiCoreDriver/protocol_fe.o \
    drivers/tee/gud/510/MobiCoreDriver/session.o \
    drivers/tee/gud/510/MobiCoreDriver/teeclientapi.o \
    drivers/tee/gud/510/MobiCoreDriver/user.o \
    drivers/tee/gud/510/MobiCoreDriver/vlx_be.o \
    drivers/tee/gud/510/MobiCoreDriver/vlx_common.o \
    drivers/tee/gud/510/MobiCoreDriver/vlx_fe.o \
    drivers/tee/gud/510/MobiCoreDriver/xen_be.o \
    drivers/tee/gud/510/MobiCoreDriver/xen_common.o \
    drivers/tee/gud/510/MobiCoreDriver/xen_fe.o

# 9. Batch 1: Storage & DMA
ccflags-y += -I$(KS)/drivers/dma/mediatek \
             -I$(DM)/drivers/dma/mediatek

obj-m += ufs-mediatek-mod.o
ufs-mediatek-mod-y := \
    drivers/ufs/ufs-mediatek.o \
    drivers/ufs/ufs-mediatek-sysfs.o \
    drivers/ufs/ufs-mediatek-mimic.o \
    drivers/ufs/ufs-mediatek-mbrain.o

obj-m += mtk-cqdma.o
mtk-cqdma-y := drivers/dma/mediatek/mtk-cqdma.o

obj-m += mtk-uart-apdma.o
mtk-uart-apdma-y := drivers/dma/mediatek/mtk-uart-apdma.o
CFLAGS_drivers/dma/mediatek/mtk-uart-apdma.o := -DCONFIG_MTK_UARTHUB=1

# 10. Batch 2: Power / Charging / Gauge / Type-C
ccflags-y += -I$(DM)/drivers/power/supply \
             -I$(DM)/drivers/power/supply/ufcs \
             -I$(DM)/drivers/misc/mediatek/typec/tcpc \
             -I$(DM)/drivers/misc/mediatek/typec/tcpc/inc \
             -I$(DM)/drivers/mfd \
             -DCONFIG_RT_REGMAP=1 \
             -DCONFIG_USB_POWER_DELIVERY=1 \
             -DCONFIG_TCPC_CLASS=1

obj-m += pd_dbg_info.o
pd_dbg_info-y := drivers/misc/mediatek/typec/tcpc/pd_dbg_info.o

obj-m += tcpc_class.o
tcpc_class-y := \
    drivers/misc/mediatek/typec/tcpc/rt-regmap.o \
    drivers/misc/mediatek/typec/tcpc/tcpci.o \
    drivers/misc/mediatek/typec/tcpc/tcpci_alert.o \
    drivers/misc/mediatek/typec/tcpc/tcpci_core.o \
    drivers/misc/mediatek/typec/tcpc/tcpci_timer.o \
    drivers/misc/mediatek/typec/tcpc/tcpci_typec.o \
    drivers/misc/mediatek/typec/tcpc/tcpm.o \
    drivers/misc/mediatek/typec/tcpc/pd_core.o \
    drivers/misc/mediatek/typec/tcpc/pd_dpm_alt_mode_dp.o \
    drivers/misc/mediatek/typec/tcpc/pd_dpm_core.o \
    drivers/misc/mediatek/typec/tcpc/pd_dpm_pdo_select.o \
    drivers/misc/mediatek/typec/tcpc/pd_dpm_reaction.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_com.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_dbg.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_dfp.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_dr.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_drs.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_prs.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_snk.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_src.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_ufp.o \
    drivers/misc/mediatek/typec/tcpc/pd_policy_engine_vcs.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_com.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_dbg.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_drs.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_prs.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_snk.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_src.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_tcp.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_vcs.o \
    drivers/misc/mediatek/typec/tcpc/pd_process_evt_vdm.o \
    drivers/misc/mediatek/typec/tcpc/tcpci_event.o \
    drivers/misc/mediatek/typec/tcpc/pd_dpm_mmi_adapter.o

obj-m += tcpc_rt1711h.o
tcpc_rt1711h-y := drivers/misc/mediatek/typec/tcpc/tcpc_rt1711h.o

obj-m += rt_pd_manager.o
rt_pd_manager-y := drivers/misc/mediatek/typec/tcpc/rt_pd_manager.o

obj-m += charger_class.o
charger_class-y := drivers/power/supply/charger_class.o

obj-m += adapter_class.o
adapter_class-y := drivers/power/supply/adapter_class.o

obj-m += mtk_charger_algorithm_class.o
mtk_charger_algorithm_class-y := drivers/power/supply/mtk_charger_algorithm_class.o

obj-m += mtk_battery_manager.o
mtk_battery_manager-y := \
    drivers/power/supply/mtk-battery-manager.o \
    drivers/power/supply/mtk_battery_interface.o

obj-m += mtk_charger_framework.o
mtk_charger_framework-y := \
    drivers/power/supply/mtk_adapter_switch.o \
    drivers/power/supply/mtk_basic_charger.o \
    drivers/power/supply/mtk_charger.o \
    drivers/power/supply/mtk_charger_intf.o \
    drivers/power/supply/mtk_pulse_charger.o
CFLAGS_drivers/power/supply/mtk_charger.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_basic_charger.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_charger_intf.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_adapter_switch.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pulse_charger.o += -DMTK_BASE=1

obj-m += mtk_chg_type_det.o
mtk_chg_type_det-y := drivers/power/supply/mtk_chg_type_det.o

obj-m += mtk_pd_adapter.o
mtk_pd_adapter-y := drivers/power/supply/mtk_pd_adapter.o
CFLAGS_drivers/power/supply/mtk_pd_adapter.o += -DMTK_BASE=1

obj-m += mtk_pd_charging.o
mtk_pd_charging-y := \
    drivers/power/supply/mtk_pd.o \
    drivers/power/supply/mtk_pd_hal.o
CFLAGS_drivers/power/supply/mtk_pd.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pd_hal.o += -DMTK_BASE=1

obj-m += mtk_rfc_adapter.o
mtk_rfc_adapter-y := drivers/power/supply/mtk_rfc_adapter.o

# Charging algorithms and Transsion RFC adapter.
obj-m += mtk_pep.o mtk_pep20.o mtk_pep40.o
mtk_pep-y := drivers/power/supply/mtk_pe.o \
    drivers/power/supply/mtk_pe_hal.o
mtk_pep20-y := drivers/power/supply/mtk_pe2.o \
    drivers/power/supply/mtk_pe2_hal.o
mtk_pep40-y := drivers/power/supply/mtk_pe4.o \
    drivers/power/supply/mtk_pe4_hal.o
CFLAGS_drivers/power/supply/mtk_pe.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe_hal.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe2.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe2_hal.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe4.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe4_hal.o += -DMTK_BASE=1

obj-m += mtk_pep50.o
mtk_pep50-y := drivers/power/supply/mtk_pe5.o \
    drivers/power/supply/mtk_pe5_hal.o
CFLAGS_drivers/power/supply/mtk_pe5.o += -DMTK_BASE=1
CFLAGS_drivers/power/supply/mtk_pe5_hal.o += -DMTK_BASE=1

obj-m += mt6358_battery.o
mt6358_battery-y := \
    drivers/power/supply/mtk_battery.o \
    drivers/power/supply/mtk_battery_algo.o \
    drivers/power/supply/mtk_battery_coulomb_service.o \
    drivers/power/supply/mtk_battery_daemon.o \
    drivers/power/supply/mtk_battery_interface.o \
    drivers/power/supply/mt6358-gauge.o

# 11. Batch 3: CPUFreq / DVFSRC / Thermal / Interconnect / LEDs / Vibrator / MML
ccflags-y += -I$(DM)/drivers/cpufreq \
             -I$(DM)/drivers/misc/mediatek/dvfsrc \
             -I$(DM)/drivers/leds \
             -I$(DM)/drivers/media/platform/mtk-vcodec \
             -DCONFIG_MTK_DVFSRC_HELPER=1 \
             -DCONFIG_INTERCONNECT_MTK_EXTENSION=1

obj-m += mediatek-cpufreq-hw.o
mediatek-cpufreq-hw-y := \
    drivers/cpufreq/mediatek-cpufreq-hw_main.o \
    drivers/cpufreq/mediatek-cpufreq-hw_fdvfs.o

obj-m += mtk-dvfsrc-devfreq.o
mtk-dvfsrc-devfreq-y := drivers/devfreq/mtk-dvfsrc-devfreq.o

obj-m += mtk-dvfsrc-helper.o
mtk-dvfsrc-helper-y := \
    drivers/misc/mediatek/dvfsrc/dvfsrc-helper.o \
    drivers/misc/mediatek/dvfsrc/dvfsrc-debug-v3.o \
    drivers/misc/mediatek/dvfsrc/dvfsrc-sysfs.o \
    drivers/misc/mediatek/dvfsrc/dvfsrc-debug-v2.o

obj-m += mtk-icc-core.o
mtk-icc-core-y := drivers/misc/mediatek/mtk-interconnect/core.o
CFLAGS_drivers/misc/mediatek/mtk-interconnect/core.o := -DCONFIG_INTERCONNECT_MTK_EXTENSION=1 -iquote $(DM)/drivers/misc/mediatek/mtk-interconnect

obj-m += thermal_interface.o
thermal_interface-y := drivers/thermal/mediatek/thermal_interface.o
CFLAGS_drivers/thermal/mediatek/thermal_interface.o := -DCONFIG_MTK_DVFSRC_HELPER=1 -DCONFIG_DEVICE_MODULES_DRM_MEDIATEK=1 -DCONFIG_MTK_DRAMC=1

obj-m += thermal_trace.o
thermal_trace-y := drivers/thermal/mediatek/thermal_trace.o
CFLAGS_drivers/thermal/mediatek/thermal_trace.o := -DCONFIG_MTK_MD_THERMAL=1 -iquote $(DM)/drivers/thermal/mediatek

obj-m += board_temp.o
board_temp-y := drivers/thermal/mediatek/board_temp.o

obj-m += pmic_temp.o
pmic_temp-y := drivers/thermal/mediatek/pmic_temp.o

obj-m += backlight_cooling.o
backlight_cooling-y := drivers/thermal/mediatek/backlight_cooling.o

obj-m += charger_cooling.o
charger_cooling-y := drivers/thermal/mediatek/charger_cooling.o

obj-m += md_cooling_all.o
md_cooling_all-y := \
    drivers/thermal/mediatek/md_cooling.o \
    drivers/thermal/mediatek/md_cooling_debugfs.o
CFLAGS_drivers/thermal/mediatek/md_cooling.o := -DCONFIG_MTK_MD_THERMAL=1 -iquote $(DM)/drivers/thermal/mediatek

obj-m += leds-mtk-disp.o
leds-mtk-disp-y := drivers/leds/leds-mtk-disp.o

obj-m += regulator-vibrator.o
regulator-vibrator-y := drivers/leds/regulator-vibrator.o

obj-m += mtk-mml.o
mtk-mml-y := \
    drivers/gpu/drm/mediatek/mml/DpTileScaler.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-aal.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-adaptor.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-buf.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-c3d.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-chist.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-color.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-core.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-dbgtp.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-dle-adaptor.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-dpc.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-driver.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-drm-adaptor.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-fg.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-fg-fw.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-hdr.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-m2m-adaptor.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-merge.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-monitor.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-mutex.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-pq-birsz.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-pq-birsz-fw.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-pq-core.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-pq-rdma.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-rdma.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-rrot.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-rsz.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-rsz-fw.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-scmi.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-sys.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-tcc.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-tdshp.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-tile.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-wdma.o \
    drivers/gpu/drm/mediatek/mml/mtk-mml-wrot.o \
    drivers/gpu/drm/mediatek/mml/tile_core.o \
    drivers/gpu/drm/mediatek/mml/tile_mdp_func.o

# 12. Batch 4: Co-processors / IPC / QoS / Clkbuf / FHCTL
ccflags-y += -I$(KS)/drivers/firmware/arm_scmi \
             -I$(KS)/drivers/rpmsg \
             -I$(DM)/drivers/misc/mediatek/mcupm/include \
             -I$(DM)/drivers/misc/mediatek/mcupm/v2/include \
             -I$(DM)/drivers/misc/mediatek/scp/rv \
             -I$(DM)/drivers/misc/mediatek/sspm/v3/include \
             -DMTK_SCMI=1

obj-m += mtk-mbox.o
mtk-mbox-y := drivers/soc/mediatek/mtk-mbox.o

obj-m += mtk-mbox-mailbox.o
mtk-mbox-mailbox-y := drivers/mailbox/mtk-mbox-mailbox.o

obj-m += mtk_rpmsg_mbox.o
mtk_rpmsg_mbox-y := drivers/rpmsg/mtk_rpmsg_mbox.o

obj-m += mtk_tinysys_ipi.o
mtk_tinysys_ipi-y := drivers/soc/mediatek/mtk_tinysys_ipi.o

obj-m += tinysys-scmi.o
tinysys-scmi-y := \
    drivers/misc/mediatek/tinysys_scmi/tinysys-scmi-drv.o \
    drivers/misc/mediatek/tinysys_scmi/tinysys.o

obj-m += sspm_v3.o
sspm_v3-y := \
    drivers/misc/mediatek/sspm/v3/sspm_helper.o \
    drivers/misc/mediatek/sspm/v3/sspm_logger_impl.o \
    drivers/misc/mediatek/sspm/v3/sspm_plt.o \
    drivers/misc/mediatek/sspm/v3/sspm_reservedmem.o \
    drivers/misc/mediatek/sspm/v3/sspm_sysfs.o \
    drivers/misc/mediatek/sspm/v3/sspm_timesync.o

obj-m += mtk_qos.o
mtk_qos-y := \
    drivers/misc/mediatek/qos/mtk_qos_common.o \
    drivers/misc/mediatek/qos/mtk_qos_bound.o \
    drivers/misc/mediatek/qos/mtk_qos_sysfs.o \
    drivers/misc/mediatek/qos/mtk_qos_share.o \
    drivers/misc/mediatek/qos/qos-v6893.o \
    drivers/misc/mediatek/qos/mtk_qos_scmi.o

CM_MGR_CFLAGS := \
    -DCONFIG_MTK_CM_IPI=1 \
    -DCONFIG_MTK_DVFSRC=1 \
    -DCONFIG_MTK_DRAMC=1 \
    -I$(DM)/drivers/misc/mediatek/cm_mgr_legacy_v1 \
    -I$(DM)/drivers/gpu/drm/mediatek/mediatek_v2 \
    -I$(DM)/drivers/misc/mediatek/tinysys_scmi \
    -I$(DM)/drivers/misc/mediatek/include/mt-plat \
    -I$(DM)/include
obj-m += mtk_cm_ipi.o
mtk_cm_ipi-y := drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_ipi.o
CFLAGS_drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_ipi.o := $(CM_MGR_CFLAGS)
obj-m += mtk_cm_mgr.o
mtk_cm_mgr-y := drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_mgr_common.o
CFLAGS_drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_mgr_common.o := $(CM_MGR_CFLAGS)
obj-m += mtk_cm_mgr_mt6789.o
mtk_cm_mgr_mt6789-y := drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_mgr_mt6789.o
CFLAGS_drivers/misc/mediatek/cm_mgr_legacy_v1/mtk_cm_mgr_mt6789.o := $(CM_MGR_CFLAGS)

obj-m += mcupm.o
mcupm-y := \
    drivers/misc/mediatek/mcupm/v2/mcupm_driver.o \
    drivers/misc/mediatek/mcupm/v2/mcupm_plt.o \
    drivers/misc/mediatek/mcupm/v2/mcupm_logger.o \
    drivers/misc/mediatek/mcupm/v2/mcupm_timesync.o

obj-m += scp.o
scp-y := \
    drivers/misc/mediatek/scp/rv/scp_helper.o \
    drivers/misc/mediatek/scp/rv/scp_excep.o \
    drivers/misc/mediatek/scp/rv/scp_wrapper_ipi.o \
    drivers/misc/mediatek/scp/rv/scp_irq.o \
    drivers/misc/mediatek/scp/rv/scp_logger.o \
    drivers/misc/mediatek/scp/rv/scp_l1c.o \
    drivers/misc/mediatek/scp/rv/scp_scpctl.o \
    drivers/misc/mediatek/scp/rv/scp_chre_manager.o \
    drivers/misc/mediatek/scp/rv/scp_feature_table.o \
    drivers/misc/mediatek/scp/rv/scp_awake.o \
    drivers/misc/mediatek/scp/rv/scp_dvfs.o \
    drivers/misc/mediatek/scp/rv/scp_hwvoter_dbg.o \
    drivers/misc/mediatek/scp/rv/scp_low_pwr_dbg.o \
    drivers/misc/mediatek/scp/rv/scp_mbrain_dbg.o \
    drivers/misc/mediatek/scp/rv/scp_tmon_dbg.o \
    drivers/misc/mediatek/scp/rv/sap.o
CFLAGS_drivers/misc/mediatek/scp/rv/sap.o := -DCONFIG_MTK_TINYSYS_SAP_SUPPORT=1
CFLAGS_drivers/misc/mediatek/scp/rv/scp_dvfs.o := -DCONFIG_DEVICE_MODULES_MFD_MT6397=1

obj-m += clkbuf.o
clkbuf-y := \
    drivers/misc/mediatek/clkbuf/src/clkbuf-ctrl.o \
    drivers/misc/mediatek/clkbuf/src/clkbuf-pmic.o \
    drivers/misc/mediatek/clkbuf/src/srclken.o \
    drivers/misc/mediatek/clkbuf/src/clkbuf-pmif.o \
    drivers/misc/mediatek/clkbuf/src/platform-hdlr.o \
    drivers/misc/mediatek/clkbuf/src/clkbuf-debug.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6357.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6358.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6358-tb.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6359p.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6366.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6366-tb.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6685.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6685-tb.o \
    drivers/misc/mediatek/clkbuf/src/dcxo-6687.o \
    drivers/misc/mediatek/clkbuf/src/pmif-data-v1.o \
    drivers/misc/mediatek/clkbuf/src/src-data-v1.o \
    drivers/misc/mediatek/clkbuf/src/src-data-v2.o \
    drivers/misc/mediatek/clkbuf/src/src-data-v3.o

obj-m += fhctl.o
fhctl-y := \
    drivers/clk/mediatek/clk-fhctl-ap.o \
    drivers/clk/mediatek/clk-fhctl-debug.o \
    drivers/clk/mediatek/clk-fhctl-pll.o \
    drivers/clk/mediatek/clk-fhctl.o \
    drivers/clk/mediatek/clk-fhctl-mcupm.o
CFLAGS_drivers/clk/mediatek/clk-fhctl.o := -DCONFIG_COMMON_CLK_MTK_FREQ_HOPPING_MCUPM=1

# 13. Batch 5: Audio MT6789 / MT6366
ccflags-y += -I$(DM)/sound/soc/mediatek/mt6789 \
             -I$(DM)/sound/soc/codecs \
             -I$(DM)/sound/soc/codecs/richtek \
             -I$(DM)/sound/soc/codecs/tfa98xx \
             -I$(DM)/sound/soc/mediatek/ultrasound/ultra_common \
             -I$(DM)/sound/soc/mediatek/ultrasound/ultra_scp

obj-m += mtk-afe-external.o
mtk-afe-external-y := sound/soc/mediatek/common/mtk-afe-external.o

obj-m += mtk-sp-spk-amp.o
mtk-sp-spk-amp-y := sound/soc/mediatek/common/mtk-sp-spk-amp.o

obj-m += snd-soc-mtk-common.o
snd-soc-mtk-common-y := \
    sound/soc/mediatek/common/mtk-afe-platform-driver.o \
    sound/soc/mediatek/common/mtk-afe-fe-dai.o \
    sound/soc/mediatek/common/mtk-mmap-ion.o \
    sound/soc/mediatek/common/mtk-usb-offload-ops.o \
    sound/soc/mediatek/common/mtk-sram-manager.o \
    sound/soc/mediatek/common/mtk-sp-pcm-ops.o \
    sound/soc/mediatek/common/mtk-afe-debug.o

obj-m += snd-soc-mt6789-afe.o
snd-soc-mt6789-afe-y := \
    sound/soc/mediatek/mt6789/mt6789-afe-pcm.o \
    sound/soc/mediatek/mt6789/mt6789-afe-clk.o \
    sound/soc/mediatek/mt6789/mt6789-afe-gpio.o \
    sound/soc/mediatek/mt6789/mt6789-dai-adda.o \
    sound/soc/mediatek/mt6789/mt6789-afe-control.o \
    sound/soc/mediatek/mt6789/mt6789-dai-i2s.o \
    sound/soc/mediatek/mt6789/mt6789-dai-hw-gain.o \
    sound/soc/mediatek/mt6789/mt6789-dai-src.o \
    sound/soc/mediatek/mt6789/mt6789-dai-pcm.o \
    sound/soc/mediatek/mt6789/mt6789-dai-hostless.o \
    sound/soc/mediatek/mt6789/mt6789-misc-control.o

obj-m += mt6358-accdet.o
mt6358-accdet-y := sound/soc/codecs/mt6358-accdet.o

obj-m += snd-soc-mt6366.o
snd-soc-mt6366-y := sound/soc/codecs/mt6358.o
CFLAGS_sound/soc/codecs/mt6358.o += -DCONFIG_SND_SOC_MT6358_ACCDET=1

obj-m += mt6789-mt6366.o
mt6789-mt6366-y := sound/soc/mediatek/mt6789/mt6789-mt6366.o
CFLAGS_sound/soc/mediatek/mt6789/mt6789-mt6366.o += -DCONFIG_DEVICE_MODULES_SND_SOC_MTK_BTCVSD=1 -DCONFIG_SND_SOC_MT6358_ACCDET=1

# 14. Batch 6: Flashlight / Sensors / Modem / TrustedMem / SecHeap / BTIF
ccflags-y += -I$(DM)/drivers/misc/mediatek/flashlight \
             -I$(DM)/drivers/misc/mediatek/sensor/2.0/core \
             -I$(DM)/drivers/misc/mediatek/sensor/2.0/sensorhub \
             -I$(DM)/drivers/misc/mediatek/ccci_util \
             -I$(DM)/drivers/misc/mediatek/ccmni \
             -I$(DM)/drivers/misc/mediatek/eccci/inc \
             -I$(DM)/drivers/misc/mediatek/c2k_ccci \
             -I$(DM)/drivers/misc/mediatek/btif/common/inc \
             -I$(DM)/drivers/misc/mediatek/btif/common/plat_inc \
             -I$(DM)/drivers/misc/mediatek/trusted_mem \
             -I$(DM)/drivers/misc/mediatek/trusted_mem/ssheap \
             -I$(DM)/drivers/misc/mediatek/trusted_mem/ssmr \
             -I$(DM)/drivers/misc/mediatek/trusted_mem/tmemperf \
             -DBTIF_DBG_SUPPORT=0 \
             -DTEE_DEVICES_SUPPORT=1 \
             -DCONFIG_MTK_TRUSTED_MEMORY_SUBSYSTEM=1 \
             -DCONFIG_MTK_SECURE_MEM_SUPPORT=1

obj-m += flashlight.o
flashlight-y := \
    drivers/misc/mediatek/flashlight/flashlight-core.o \
    drivers/misc/mediatek/flashlight/flashlight-device.o
CFLAGS_drivers/misc/mediatek/flashlight/flashlight-device.o := \
    -DCONFIG_MTK_FLASHLIGHT_OCP81375=1

obj-m += hf_manager.o
hf_manager-y := drivers/misc/mediatek/sensor/2.0/core/hf_manager.o

obj-m += sensorhub.o
sensorhub-y := \
    drivers/misc/mediatek/sensor/2.0/sensorhub/tiny_crc8.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/tiny_crc32.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/ready.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/ipi_comm.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/sensor_comm.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/sensor_list.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/transceiver.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/share_memory.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/timesync.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/debug.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/custom_cmd.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/sensor_freq.o \
    drivers/misc/mediatek/sensor/2.0/sensorhub/sap_custom_cmd.o
CFLAGS_drivers/misc/mediatek/sensor/2.0/sensorhub/sap_custom_cmd.o := -DCONFIG_MTK_TINYSYS_SAP_SUPPORT=1

obj-m += ccci_util_lib.o
ccci_util_lib-y := \
    drivers/misc/mediatek/ccci_util/ccci_private_log.o \
    drivers/misc/mediatek/ccci_util/ccci_util_boot_args.o \
    drivers/misc/mediatek/ccci_util/ccci_util_broadcast.o \
    drivers/misc/mediatek/ccci_util/ccci_util_dummy.o \
    drivers/misc/mediatek/ccci_util/ccci_util_img_parsing.o \
    drivers/misc/mediatek/ccci_util/ccci_util_ld_md_errno.o \
    drivers/misc/mediatek/ccci_util/ccci_util_lib_fo.o \
    drivers/misc/mediatek/ccci_util/ccci_util_lib_load_img.o \
    drivers/misc/mediatek/ccci_util/ccci_util_lib_main.o \
    drivers/misc/mediatek/ccci_util/ccci_util_lib_reserved_mem.o \
    drivers/misc/mediatek/ccci_util/ccci_util_lib_sys.o \
    drivers/misc/mediatek/ccci_util/ccci_util_md_mem.o \
    drivers/misc/mediatek/ccci_util/ccci_util_md_rat.o \
    drivers/misc/mediatek/ccci_util/ccci_util_pin_broadcast.o \
    drivers/misc/mediatek/ccci_util/ccci_util_sib.o

obj-m += ccmni.o
ccmni-y := drivers/misc/mediatek/ccmni/ccmni.o
CFLAGS_drivers/misc/mediatek/ccmni/ccmni.o := -I$(DM)/drivers/misc/mediatek/rps

obj-m += btif_drv.o
btif_drv-y := \
    drivers/misc/mediatek/btif/common/mtk_btif.o \
    drivers/misc/mediatek/btif/common/mtk_btif_exp.o \
    drivers/misc/mediatek/btif/common/btif_dma_plat.o \
    drivers/misc/mediatek/btif/common/btif_plat.o

obj-m += trusted_mem.o
trusted_mem-y := \
    drivers/misc/mediatek/trusted_mem/alloc_api.o \
    drivers/misc/mediatek/trusted_mem/dev_mgr.o \
    drivers/misc/mediatek/trusted_mem/entry.o \
    drivers/misc/mediatek/trusted_mem/peer_mgr.o \
    drivers/misc/mediatek/trusted_mem/proc.o \
    drivers/misc/mediatek/trusted_mem/region_mgr.o \
    drivers/misc/mediatek/trusted_mem/ssheap_proc.o \
    drivers/misc/mediatek/trusted_mem/ssheap/ssheap_lib.o \
    drivers/misc/mediatek/trusted_mem/ssmr_mgr.o \
    drivers/misc/mediatek/trusted_mem/ssmr/memory_ssmr.o \
    drivers/misc/mediatek/trusted_mem/tee_devices.o \
    drivers/misc/mediatek/trusted_mem/tee_impl/tee_invoke.o \
    drivers/misc/mediatek/trusted_mem/tee_impl/tee_ops.o
CFLAGS_drivers/misc/mediatek/trusted_mem/tee_impl/tee_ops.o := -I$(DM)/drivers/tee/gud/510/MobiCoreDriver/public/GP

obj-m += mtk_sec_heap.o
mtk_sec_heap-y := \
    drivers/dma-buf/heaps/mtk_sec_heap_main.o \
    drivers/dma-buf/heaps/mtk_tmem_interop.o
CFLAGS_drivers/dma-buf/heaps/mtk_sec_heap_main.o := -DCONFIG_MTK_PROT_MEM_SSHEAP_V2=1
CFLAGS_drivers/dma-buf/heaps/mtk_tmem_interop.o := -DCONFIG_MTK_PROT_MEM_SSHEAP_V2=1 -include $(DM)/drivers/misc/mediatek/include/pkvm_mgmt/pkvm_mgmt.h

# 15. MT6375 Sub-PMIC / ADC / Charger / TCPC (X6837 Battery & Charging)
obj-m += mt6375.o
mt6375-y := drivers/mfd/mt6375.o

obj-m += mt6375-adc.o
mt6375-adc-y := drivers/iio/adc/mt6375-adc.o

obj-m += mt6375-auxadc.o
mt6375-auxadc-y := drivers/iio/adc/mt6375-auxadc.o

obj-m += mt6375-charger.o
mt6375-charger-y := drivers/power/supply/mt6375-charger.o
CFLAGS_drivers/power/supply/mt6375-charger.o := \
    -I$(DM)/drivers/power/supply \
    -I$(DM)/drivers/misc/mediatek/typec/tcpc/inc \
    -I$(DM)/drivers/misc/mediatek/power_throttling

obj-m += tcpc_mt6375.o
tcpc_mt6375-y := drivers/misc/mediatek/typec/tcpc/tcpc_mt6375.o
CFLAGS_drivers/misc/mediatek/typec/tcpc/tcpc_mt6375.o := \
    -I$(DM)/drivers/misc/mediatek/typec/tcpc/inc \
    -I$(DM)/drivers/misc/mediatek/typec/tcpc \
    -I$(DM)/drivers/power/supply

# 16. ECCCI Modem / Baseband / RIL (MT6789)
ccflags-y += -DCCCI_KMODULE_ENABLE \
             -I$(DM)/drivers/misc/mediatek/eccci \
             -I$(DM)/drivers/misc/mediatek/eccci/inc \
             -I$(DM)/drivers/misc/mediatek/eccci/fsm \
             -I$(DM)/drivers/misc/mediatek/eccci/hif \
             -I$(DM)/drivers/misc/mediatek/eccci/port \
             -I$(DM)/drivers/misc/mediatek/eccci/udc \
             -I$(DM)/drivers/misc/mediatek/eccci/udc/udc_lib_inc \
             -I$(DM)/drivers/misc/mediatek/conn_md/include \
             -I$(DM)/drivers/misc/mediatek/mdpm \
             -I$(DM)/drivers/misc/mediatek/pbm \
             -I$(DM)/drivers/misc/mediatek/slbc \
             -I$(DM)/drivers/misc/mediatek/memory-amms \
             -I$(DM)/drivers/misc/mediatek/scp/include \
             -I$(DM)/drivers/misc/mediatek/scp/rv

obj-m += mtk_mdpm.o
mtk_mdpm-y := drivers/misc/mediatek/mdpm/mtk_mdpm.o
CFLAGS_drivers/misc/mediatek/mdpm/mtk_mdpm.o += -DCONFIG_MTK_ECCCI_DRIVER=1

obj-m += ccci_auxadc.o
ccci_auxadc-y := drivers/misc/mediatek/eccci/ccci_auxadc.o

obj-m += ccci_ccif.o
ccci_ccif-y := \
    drivers/misc/mediatek/eccci/hif/ccci_hif_ccif.o \
    drivers/misc/mediatek/eccci/hif/ccci_ringbuf.o

obj-m += ccci_dpmaif.o
ccci_dpmaif-y := \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_bat.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_com.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_debug.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_drv_com.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_drv_v1.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_drv_v2.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_drv_v3.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_page_pool.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_resv_mem.o \
    drivers/misc/mediatek/eccci/hif/ccci_dpmaif_v1_6789.o \
    drivers/misc/mediatek/eccci/hif/md_spd_dvfs_fn.o \
    drivers/misc/mediatek/eccci/hif/md_spd_dvfs_method.o \
    drivers/misc/mediatek/eccci/hif/net_pool.o \
    drivers/misc/mediatek/eccci/hif/net_speed.o

obj-m += ccci_fsm_scp.o
ccci_fsm_scp-y := drivers/misc/mediatek/eccci/fsm/ccci_fsm_scp_c.o

obj-m += ccci_md_all.o
ccci_md_all-y := \
    drivers/misc/mediatek/eccci/ccci_bm.o \
    drivers/misc/mediatek/eccci/ccci_core.o \
    drivers/misc/mediatek/eccci/ccci_modem.o \
    drivers/misc/mediatek/eccci/port/ccci_mbrain.o \
    drivers/misc/mediatek/eccci/port/ccci_swtp.o \
    drivers/misc/mediatek/eccci/port/port_cfg.o \
    drivers/misc/mediatek/eccci/port/port_char.o \
    drivers/misc/mediatek/eccci/port/port_ctlmsg.o \
    drivers/misc/mediatek/eccci/port/port_ipc.o \
    drivers/misc/mediatek/eccci/port/port_kernel_interface.o \
    drivers/misc/mediatek/eccci/port/port_poller.o \
    drivers/misc/mediatek/eccci/port/port_proxy.o \
    drivers/misc/mediatek/eccci/port/port_rpc.o \
    drivers/misc/mediatek/eccci/port/port_smem.o \
    drivers/misc/mediatek/eccci/port/port_sysmsg.o \
    drivers/misc/mediatek/eccci/port/port_udc.o \
    drivers/misc/mediatek/eccci/udc/udc.o \
    drivers/misc/mediatek/eccci/hif/ccci_hif.o \
    drivers/misc/mediatek/eccci/fsm/ap_md_mem.o \
    drivers/misc/mediatek/eccci/fsm/ap_md_reg_dump.o \
    drivers/misc/mediatek/eccci/fsm/ap_md_reg_dump_gen93.o \
    drivers/misc/mediatek/eccci/fsm/ap_md_reg_dump_gen95.o \
    drivers/misc/mediatek/eccci/fsm/ap_md_reg_dump_gen97.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm_ee.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm_ioctl.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm_monitor.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm_poller.o \
    drivers/misc/mediatek/eccci/fsm/ccci_fsm_sys.o \
    drivers/misc/mediatek/eccci/fsm/mdee_dumper_v1.o \
    drivers/misc/mediatek/eccci/fsm/mdee_dumper_v2.o \
    drivers/misc/mediatek/eccci/fsm/mdee_dumper_v3.o \
    drivers/misc/mediatek/eccci/fsm/mdee_dumper_v5.o \
    drivers/misc/mediatek/eccci/fsm/mdee_dumper_v6.o \
    drivers/misc/mediatek/eccci/fsm/md_sys1_platform.o \
    drivers/misc/mediatek/eccci/fsm/modem_sys1.o
CFLAGS_drivers/misc/mediatek/eccci/port/port_sysmsg.o := -DCONFIG_DEVICE_MODULES_DRM_MEDIATEK=1 -I$(DM)/drivers/gpu/drm/mediatek/mediatek_v2

# 17. Media C2 Video Codec (MTK VCU + VCODEC DEC/ENC)
VCODEC_CFLAGS := -I$(DM)/drivers/media/platform/mtk-vcodec \
                 -I$(DM)/drivers/media/platform/mtk-vcodec/vdec \
                 -I$(DM)/drivers/media/platform/mtk-vcodec/venc \
                 -I$(DM)/drivers/media/platform/mtk-vcodec/vdvfs_vqos \
                 -I$(DM)/drivers/media/platform/mtk-vcu \
                 -I$(DM)/drivers/misc/mediatek/smi \
                 -I$(DM)/drivers/misc/mediatek/slbc \
                 -I$(DM)/drivers/misc/mediatek/cpufreq_lite \
                 -I$(DM)/drivers/misc/mediatek/vcp/rv \
                 -I$(DM)/drivers/misc/mediatek/vcp/include \
                 -I$(DM)/drivers/misc/mediatek/iommu \
                 -I$(DM)/drivers/misc/mediatek/include/mt-plat \
                 -DCONFIG_VIDEO_MEDIATEK_VCU=1 \
                 -DCONFIG_VIDEO_MEDIATEK_VCODEC=1 \
                 -include $(DM)/include/dt-bindings/memory/mtk-memory-port.h

obj-m += mtk-vcu.o
mtk-vcu-y := \
    drivers/media/platform/mtk-vcu/mtk_vcu.o \
    drivers/media/platform/mtk-vcu/mtk_vcodec_mem.o
CFLAGS_drivers/media/platform/mtk-vcu/mtk_vcu.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcu/mtk_vcodec_mem.o := $(VCODEC_CFLAGS)

obj-m += mtk-vcodec-common.o
mtk-vcodec-common-y := \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_util.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_intr.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_fence.o
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_util.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_intr.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_fence.o := $(VCODEC_CFLAGS)

obj-m += mtk-vcodec-dec.o
mtk-vcodec-dec-y := \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_drv.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_dec.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_pm.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_slc.o \
    drivers/media/platform/mtk-vcodec/vdec_drv_if.o \
    drivers/media/platform/mtk-vcodec/vdvfs_vqos/mtk_vcodec_dec_pm_plat.o \
    drivers/media/platform/mtk-vcodec/vdvfs_vqos/vcodec_dvfs.o \
    drivers/media/platform/mtk-vcodec/vdec/vdec_common_if.o \
    drivers/media/platform/mtk-vcodec/vdec/vdec_vcu_if.o
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_drv.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_dec.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_pm.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_dec_slc.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdec_drv_if.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdvfs_vqos/mtk_vcodec_dec_pm_plat.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdvfs_vqos/vcodec_dvfs.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdec/vdec_common_if.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdec/vdec_vcu_if.o := $(VCODEC_CFLAGS)

obj-m += mtk-vcodec-enc.o
mtk-vcodec-enc-y := \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_enc_drv.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_enc.o \
    drivers/media/platform/mtk-vcodec/mtk_vcodec_enc_pm.o \
    drivers/media/platform/mtk-vcodec/venc_drv_if.o \
    drivers/media/platform/mtk-vcodec/vdvfs_vqos/mtk_vcodec_enc_pm_plat.o \
    drivers/media/platform/mtk-vcodec/vdvfs_vqos/vcodec_dvfs.o \
    drivers/media/platform/mtk-vcodec/venc/venc_common_if.o \
    drivers/media/platform/mtk-vcodec/venc/venc_vcu_if.o
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_enc_drv.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_enc.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/mtk_vcodec_enc_pm.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/venc_drv_if.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/vdvfs_vqos/mtk_vcodec_enc_pm_plat.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/venc/venc_common_if.o := $(VCODEC_CFLAGS)
CFLAGS_drivers/media/platform/mtk-vcodec/venc/venc_vcu_if.o := $(VCODEC_CFLAGS)

# 18. VDEC-FMT + MDP (MT6789) for Media C2 YUV->RGB / Format Conversion
VDEC_FMT_CFLAGS := -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
                   -I$(DM)/drivers/misc/mediatek/cmdq/mailbox \
                   -I$(DM)/drivers/misc/mediatek/include \
                   -I$(DM)/drivers/misc/mediatek/iommu \
                   -I$(DM)/drivers/iommu
obj-m += vdec-fmt.o
vdec-fmt-y := \
    drivers/misc/mediatek/vdec_fmt/vdec_fmt_driver.o \
    drivers/misc/mediatek/vdec_fmt/vdec_fmt_pm.o \
    drivers/misc/mediatek/vdec_fmt/vdec_fmt_dmabuf.o \
    drivers/misc/mediatek/vdec_fmt/vdec_fmt_sync.o
CFLAGS_drivers/misc/mediatek/vdec_fmt/vdec_fmt_driver.o := $(VDEC_FMT_CFLAGS)
CFLAGS_drivers/misc/mediatek/vdec_fmt/vdec_fmt_pm.o := $(VDEC_FMT_CFLAGS)
CFLAGS_drivers/misc/mediatek/vdec_fmt/vdec_fmt_dmabuf.o := $(VDEC_FMT_CFLAGS)
CFLAGS_drivers/misc/mediatek/vdec_fmt/vdec_fmt_sync.o := $(VDEC_FMT_CFLAGS)

MDP_CFLAGS := -I$(DM)/drivers/misc/mediatek/mdp \
              -I$(DM)/drivers/misc/mediatek/smi \
              -I$(DM)/drivers/misc/mediatek/mmdvfs \
              -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
              -I$(DM)/drivers/misc/mediatek/include \
              -I$(DM)/drivers/misc/mediatek/mmp \
              -I$(DM)/drivers/iommu \
              -I$(DM)/drivers/misc/mediatek/iommu \
              -I$(DM)/drivers/gpu/drm/mediatek/dpc \
              -I$(DM)/drivers/misc/mediatek/cmdq/mailbox \
              -I$(DM)/drivers/dma-buf/heaps \
              -DCMDQ_LARGE_MAX_FIRSTERROR_BUFFER \
              -include $(DM)/include/dt-bindings/memory/mtk-memory-port.h
obj-m += mdp_drv_mt6789.o
mdp_drv_mt6789-y := \
    drivers/misc/mediatek/mdp/mdp_mt6789.o \
    drivers/misc/mediatek/mdp/mdp_driver.o \
    drivers/misc/mediatek/mdp/mdp_ioctl_ex.o \
    drivers/misc/mediatek/mdp/mdp_common.o \
    drivers/misc/mediatek/mdp/cmdq_record.o \
    drivers/misc/mediatek/mdp/cmdq_virtual.o \
    drivers/misc/mediatek/mdp/cmdq_device.o \
    drivers/misc/mediatek/mdp/mdp_event_common.o \
    drivers/misc/mediatek/mdp/cmdq_subsys_common.o \
    drivers/misc/mediatek/mdp/cmdq_helper_ext.o \
    drivers/misc/mediatek/mdp/cmdq_helper_inf.o \
    drivers/misc/mediatek/mdp/cmdq_mmp.o \
    drivers/misc/mediatek/mdp/mdp_fence.o \
    drivers/misc/mediatek/mdp/mdp_dpc.o
CFLAGS_drivers/misc/mediatek/mdp/mdp_mt6789.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_driver.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_ioctl_ex.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_common.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_record.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_virtual.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_device.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_event_common.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_subsys_common.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_helper_ext.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_helper_inf.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/cmdq_mmp.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_fence.o := $(MDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mdp/mdp_dpc.o := $(MDP_CFLAGS)
obj-m += drivers/misc/mediatek/typec/tcpc/tcpci_late_sync.o

# 19. X6837 Ramdisk Extcon, Chargers, Panels & Touchscreens
obj-m += extcon-mtk-usb.o
extcon-mtk-usb-y := drivers/misc/mediatek/extcon/extcon-mtk-usb.o
CFLAGS_drivers/misc/mediatek/extcon/extcon-mtk-usb.o := \
    -DCONFIG_TCPC_CLASS=1 \
    -I$(DM)/drivers/misc/mediatek/extcon \
    -I$(DM)/drivers/misc/mediatek/typec/tcpc/inc

obj-m += tran_common_class.o
tran_common_class-y := drivers/power/supply/tran_common_class.o
CFLAGS_drivers/power/supply/tran_common_class.o := -I$(DM)/drivers/power/supply

obj-m += hl7138.o
hl7138-y := drivers/power/supply/hl7138.o
CFLAGS_drivers/power/supply/hl7138.o := -I$(DM)/drivers/power/supply

obj-m += sc8950.o
sc8950-y := drivers/power/supply/sc8950.o
CFLAGS_drivers/power/supply/sc8950.o := -I$(DM)/drivers/power/supply

obj-m += rt9471.o
rt9471-y := drivers/power/supply/rt9471_mtk.o
CFLAGS_drivers/power/supply/rt9471_mtk.o := -I$(DM)/drivers/power/supply

obj-m += wireless_mt5728.o
wireless_mt5728-y := drivers/power/supply/wireless_mt5728.o
CFLAGS_drivers/power/supply/wireless_mt5728.o := -I$(DM)/drivers/power/supply

obj-m += wireless_ta.o
wireless_ta-y := drivers/power/supply/wireless_ta.o
CFLAGS_drivers/power/supply/wireless_ta.o := -I$(DM)/drivers/power/supply

obj-m += tran_chg.o
tran_chg-y := drivers/power/supply/tran_chg.o
CFLAGS_drivers/power/supply/tran_chg.o := -I$(DM)/drivers/power/supply

obj-m += tran_otg.o
tran_otg-y := drivers/power/supply/tran_otg.o
CFLAGS_drivers/power/supply/tran_otg.o := -I$(DM)/drivers/power/supply

obj-m += nfc_i2c.o
nfc_i2c-y := drivers/misc/mediatek/nfc/pn544/nfc_i2c.o

obj-m += snd-soc-fs1599.o
snd-soc-fs1599-y := sound/soc/codecs/fs15xx/snd-soc-fs1599.o

obj-m += aw862xx_haptic.o
aw862xx_haptic-y := drivers/misc/aw862xx_haptic/aw862xx_haptic.o

PANEL_X6837_CFLAGS := -I$(DM)/drivers/gpu/drm/panel \
                      -I$(DM)/drivers/gpu/drm/mediatek/mediatek_v2 \
                      -I$(KS)/drivers/gpu/drm/mediatek

obj-m += tran_drm_panel_i2c.o
tran_drm_panel_i2c-y := drivers/gpu/drm/panel/tran_drm_panel_i2c.o
CFLAGS_drivers/gpu/drm/panel/tran_drm_panel_i2c.o := $(PANEL_X6837_CFLAGS)

obj-m += ili7807s_fhdp_dsi_vdo_tm_tm_120hz_x6837.o
ili7807s_fhdp_dsi_vdo_tm_tm_120hz_x6837-y := drivers/gpu/drm/panel/panel-ili7807s-fhdp-dsi-vdo-tm.o
CFLAGS_drivers/gpu/drm/panel/panel-ili7807s-fhdp-dsi-vdo-tm.o := $(PANEL_X6837_CFLAGS)

obj-m += il77600a_fhdp_dsi_vdo_tm_tm_120hz_x6837.o
il77600a_fhdp_dsi_vdo_tm_tm_120hz_x6837-y := drivers/gpu/drm/panel/panel-il77600a-fhdp-dsi-vdo-tm.o
CFLAGS_drivers/gpu/drm/panel/panel-il77600a-fhdp-dsi-vdo-tm.o := $(PANEL_X6837_CFLAGS)

obj-m += ft8725_fhdp_dsi_vdo_lce_inx_120hz_x6837.o
ft8725_fhdp_dsi_vdo_lce_inx_120hz_x6837-y := drivers/gpu/drm/panel/panel-ft8725-fhdp-dsi-vdo-lce.o
CFLAGS_drivers/gpu/drm/panel/panel-ft8725-fhdp-dsi-vdo-lce.o := $(PANEL_X6837_CFLAGS)

obj-m += ft8725_fhdp_dsi_vdo_txd_inx_120hz_x6837.o
ft8725_fhdp_dsi_vdo_txd_inx_120hz_x6837-y := drivers/gpu/drm/panel/panel-ft8725-fhdp-dsi-vdo-txd.o
CFLAGS_drivers/gpu/drm/panel/panel-ft8725-fhdp-dsi-vdo-txd.o := $(PANEL_X6837_CFLAGS)

obj-m += nt37703_fhdp_dsi_vdo_tm_panda_120hz_x678b.o
nt37703_fhdp_dsi_vdo_tm_panda_120hz_x678b-y := drivers/gpu/drm/panel/panel-nt37703-fhdp-dsi-vdo-tm-panda-x678b.o
CFLAGS_drivers/gpu/drm/panel/panel-nt37703-fhdp-dsi-vdo-tm-panda-x678b.o := $(PANEL_X6837_CFLAGS)

obj-m += drivers/input/touchscreen/tran_touch/
obj-m += drivers/input/touchscreen/ilitek_common/
obj-m += drivers/input/touchscreen/focaltech_noflash_common/
obj-m += drivers/input/touchscreen/ft3681_common/

# 20. MTK LPM / SPM Deep Sleep (MT6789)
LPM_DIR := drivers/misc/mediatek/lpm
LPM_CFLAGS := -DMTK_LPM_MODE_MODULE \
              -DCONFIG_MTK_LOW_POWER_MODULE=1 \
              -include $(DM)/$(LPM_DIR)/inc/lpm_plat_common.h \
              -I$(DM)/$(LPM_DIR) \
              -I$(DM)/$(LPM_DIR)/inc \
              -I$(DM)/$(LPM_DIR)/inc/lpm_trace_event \
              -I$(DM)/$(LPM_DIR)/mtk_lpm_fs \
              -I$(DM)/$(LPM_DIR)/platform \
              -I$(DM)/$(LPM_DIR)/lpm_trace_event \
              -I$(DM)/$(LPM_DIR)/modules/include \
              -I$(DM)/$(LPM_DIR)/modules/platform/v1 \
              -I$(DM)/$(LPM_DIR)/modules/platform/v1/suspend

obj-m += mtk-lpm.o
mtk-lpm-y := \
    $(LPM_DIR)/lpm_module.o \
    $(LPM_DIR)/lpm_call.o \
    $(LPM_DIR)/lpm_registry.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_cpuidle_sysfs.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_lp_sysfs.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_suspend_sysfs.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_spm_sysfs.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_lpm_sysfs.o \
    $(LPM_DIR)/mtk_lpm_fs/mtk_lp_sysfs_procfs.o \
    $(LPM_DIR)/platform/lpm_platform.o \
    $(LPM_DIR)/platform/lpm_irqremain.o \
    $(LPM_DIR)/platform/lpm_resource_ctrl.o \
    $(LPM_DIR)/platform/lpm_rc.o \
    $(LPM_DIR)/platform/lpm_trace.o \
    $(LPM_DIR)/lpm_trace_event/lpm_trace_event.o
CFLAGS_$(LPM_DIR)/lpm_module.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/lpm_call.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/lpm_registry.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_cpuidle_sysfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_lp_sysfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_suspend_sysfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_spm_sysfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_lpm_sysfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/mtk_lpm_fs/mtk_lp_sysfs_procfs.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/platform/lpm_platform.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/platform/lpm_irqremain.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/platform/lpm_resource_ctrl.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/platform/lpm_rc.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/platform/lpm_trace.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/lpm_trace_event/lpm_trace_event.o := $(LPM_CFLAGS)

obj-m += mtk-lpm-plat-v1.o
mtk-lpm-plat-v1-y := \
    $(LPM_DIR)/modules/platform/v1/lpm_plat.o \
    $(LPM_DIR)/modules/platform/v1/lpm_plat_apmcu.o \
    $(LPM_DIR)/modules/platform/v1/suspend/lpm_plat_suspend.o
CFLAGS_$(LPM_DIR)/modules/platform/v1/lpm_plat.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/modules/platform/v1/lpm_plat_apmcu.o := $(LPM_CFLAGS)
CFLAGS_$(LPM_DIR)/modules/platform/v1/suspend/lpm_plat_suspend.o := $(LPM_CFLAGS)

# 21. Stock MT6789 memory, regulator, MMDVFS and MMQoS stack
#
# These are built from the device-module source tree for the 6.12 kernel.
# They intentionally remain separate modules so the existing boot image can
# be tested and rolled back without changing the GKI Image.gz.
STOCK_MM_CFLAGS := -I$(DM)/drivers/interconnect/mediatek \
                   -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
                   -I$(DM)/drivers/misc/mediatek/mm_monitor \
                   -I$(DM)/drivers/misc/mediatek/mmdvfs \
                   -I$(DM)/drivers/misc/mediatek/qos \
                   -I$(DM)/drivers/misc/mediatek/include \
                   -I$(DM)/drivers/misc/mediatek/include/mt-plat \
                   -I$(DM)/include/soc/mediatek \
                   -I$(DM)/drivers/soc/mediatek \
                   -I$(DM)/drivers/memory/mediatek \
                   -I$(KS)/drivers/interconnect \
                   -I$(KS)/drivers/interconnect/mediatek \
                   -DCONFIG_MTK_MMDVFS=1 \
                   -DCONFIG_MTK_MM_MONITOR=1 \
                   -DCONFIG_INTERCONNECT_MTK=1 \
                   -DCONFIG_INTERCONNECT_MTK_MMQOS_COMMON=1

obj-m += extdev_io_class.o
extdev_io_class-y := drivers/misc/mediatek/subpmic/extdev_io_class.o
EXTDEV_CFLAGS := -I$(DM)/drivers/misc/mediatek/subpmic
CFLAGS_drivers/misc/mediatek/subpmic/extdev_io_class.o := $(EXTDEV_CFLAGS)

obj-m += rt5133-regulator.o
rt5133-regulator-y := drivers/regulator/rt5133-regulator.o
CFLAGS_drivers/regulator/rt5133-regulator.o := $(EXTDEV_CFLAGS) -I$(KS)/drivers/regulator

obj-m += mtk-dramc.o
mtk-dramc-y := drivers/memory/mediatek/dramc.o \
               drivers/memory/mediatek/dramc_bin.o
CFLAGS_drivers/memory/mediatek/dramc.o := $(STOCK_MM_CFLAGS)
CFLAGS_drivers/memory/mediatek/dramc_bin.o := $(STOCK_MM_CFLAGS)

obj-m += emi.o
emi-y := drivers/memory/mediatek/emi-cen.o \
         drivers/memory/mediatek/emi-isu.o \
         drivers/memory/mediatek/emi-dbg.o
CFLAGS_drivers/memory/mediatek/emi-cen.o := $(STOCK_MM_CFLAGS)
CFLAGS_drivers/memory/mediatek/emi-isu.o := $(STOCK_MM_CFLAGS)
CFLAGS_drivers/memory/mediatek/emi-dbg.o := $(STOCK_MM_CFLAGS)

obj-m += emi-mpu.o
emi-mpu-y := drivers/memory/mediatek/mtk-emi-mpu.o
CFLAGS_drivers/memory/mediatek/mtk-emi-mpu.o := $(STOCK_MM_CFLAGS)

obj-m += mtk-emi.o
mtk-emi-y := drivers/interconnect/mediatek/mtk-emi.o
CFLAGS_drivers/interconnect/mediatek/mtk-emi.o := $(STOCK_MM_CFLAGS)

obj-m += mtk-mmdvfs.o
mtk-mmdvfs-y := drivers/soc/mediatek/mtk-mmdvfs.o
CFLAGS_drivers/soc/mediatek/mtk-mmdvfs.o := $(STOCK_MM_CFLAGS)

obj-m += mtk-mmdvfs-debug.o
mtk-mmdvfs-debug-y := drivers/misc/mediatek/mmdvfs/mtk-mmdvfs-debug.o
CFLAGS_drivers/misc/mediatek/mmdvfs/mtk-mmdvfs-debug.o := $(STOCK_MM_CFLAGS)

obj-m += mtk-mmdvfs-ftrace.o
mtk-mmdvfs-ftrace-y := drivers/misc/mediatek/mmdvfs/mtk-mmdvfs-ftrace.o
CFLAGS_drivers/misc/mediatek/mmdvfs/mtk-mmdvfs-ftrace.o := $(STOCK_MM_CFLAGS)

obj-m += mtk-mm-monitor-controller.o
mtk-mm-monitor-controller-y := drivers/misc/mediatek/mm_monitor/mtk-mm-monitor-controller.o
CFLAGS_drivers/misc/mediatek/mm_monitor/mtk-mm-monitor-controller.o := $(STOCK_MM_CFLAGS)

obj-m += mm-monitor-platform-mt6789.o
mm-monitor-platform-mt6789-y := drivers/misc/mediatek/mm_monitor/mm-monitor-platform-mt6789.o
CFLAGS_drivers/misc/mediatek/mm_monitor/mm-monitor-platform-mt6789.o := $(STOCK_MM_CFLAGS)

obj-m += mmqos-common.o
mmqos-common-y := drivers/interconnect/mediatek/mmqos-mtk.o \
                  drivers/interconnect/mediatek/mmqos-hrt.o \
                  drivers/interconnect/mediatek/mmqos-test.o
CFLAGS_drivers/interconnect/mediatek/mmqos-mtk.o := $(STOCK_MM_CFLAGS)
CFLAGS_drivers/interconnect/mediatek/mmqos-hrt.o := $(STOCK_MM_CFLAGS)
CFLAGS_drivers/interconnect/mediatek/mmqos-test.o := $(STOCK_MM_CFLAGS)

obj-m += mmqos-mt6789.o
mmqos-mt6789-y := drivers/interconnect/mediatek/mmqos-mt6789.o
CFLAGS_drivers/interconnect/mediatek/mmqos-mt6789.o := $(STOCK_MM_CFLAGS)

obj-m += mmqos-wrapper.o
mmqos-wrapper-y := drivers/misc/mediatek/mmqos/mmqos_wrapper.o
CFLAGS_drivers/misc/mediatek/mmqos/mmqos_wrapper.o := $(STOCK_MM_CFLAGS)

# 22. Stock battery/thermal protection, JPEG, fingerprint and networking
POWER_THROTTLE_CFLAGS := -I$(DM)/drivers/misc/mediatek/power_throttling \
                         -I$(DM)/drivers/misc/mediatek/include \
                         -I$(DM)/drivers/misc/mediatek/include/mt-plat \
                         -I$(DM)/drivers/misc/mediatek/mdpm \
                         -I$(DM)/drivers/misc/mediatek/sched/core_ctl \
                         -I$(DM)/drivers/gpu/mediatek/gpufreq \
                         -DCONFIG_MTK_POWER_THROTTLING_COMMON=1 \
                         -DCONFIG_PMIC_LBAT_SERVICE=1 \
                         -DCONFIG_PMIC_LVSYS_NOTIFY=1 \
                         -DCONFIG_MTK_BATTERY_OC_POWER_THROTTLING=1 \
                         -DCONFIG_MTK_BATTERY_PERCENT_THROTTLING=1 \
                         -DCONFIG_MTK_DYNAMIC_LOADING_POWER_THROTTLING=1 \
                         -DCONFIG_MTK_LOW_BATTERY_POWER_THROTTLING=1 \
                         -DCONFIG_MTK_MD_POWER_THROTTLING=1

obj-m += pmic-lbat-service.o
pmic-lbat-service-y := drivers/misc/mediatek/power_throttling/pmic_lbat_service.o
CFLAGS_drivers/misc/mediatek/power_throttling/pmic_lbat_service.o := $(POWER_THROTTLE_CFLAGS)

obj-m += pmic-lvsys-notify.o
pmic-lvsys-notify-y := drivers/misc/mediatek/power_throttling/pmic_lvsys_notify.o
CFLAGS_drivers/misc/mediatek/power_throttling/pmic_lvsys_notify.o := $(POWER_THROTTLE_CFLAGS)

obj-m += mtk-battery-oc-throttling.o
mtk-battery-oc-throttling-y := drivers/misc/mediatek/power_throttling/mtk_battery_oc_throttling.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_battery_oc_throttling.o := $(POWER_THROTTLE_CFLAGS) -DCONFIG_MTK_BATTERY_OC_POWER_THROTTLING=1 -DCONFIG_MTK_BATTERY_PERCENT_THROTTLING=1

obj-m += mtk-dynamic-loading-throttling.o
mtk-dynamic-loading-throttling-y := drivers/misc/mediatek/power_throttling/mtk_dynamic_loading_throttling.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_dynamic_loading_throttling.o := $(POWER_THROTTLE_CFLAGS)

obj-m += mtk-low-battery-throttling.o
mtk-low-battery-throttling-y := drivers/misc/mediatek/power_throttling/mtk_low_battery_throttling.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_low_battery_throttling.o := $(POWER_THROTTLE_CFLAGS) -DCONFIG_MTK_BATTERY_OC_POWER_THROTTLING=1 -DCONFIG_MTK_BATTERY_PERCENT_THROTTLING=1

obj-m += mtk-cpu-power-throttling.o
mtk-cpu-power-throttling-y := drivers/misc/mediatek/power_throttling/mtk_cpu_power_throttling.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_cpu_power_throttling.o := $(POWER_THROTTLE_CFLAGS) -DCONFIG_MTK_BATTERY_OC_POWER_THROTTLING=1 -DCONFIG_MTK_BATTERY_PERCENT_THROTTLING=1

obj-m += mtk-md-power-throttling.o
mtk-md-power-throttling-y := drivers/misc/mediatek/power_throttling/mtk_md_power_throttling.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_md_power_throttling.o := $(POWER_THROTTLE_CFLAGS) -DCONFIG_MTK_BATTERY_OC_POWER_THROTTLING=1 -DCONFIG_MTK_BATTERY_PERCENT_THROTTLING=1

obj-m += mtk-bp-thl.o
mtk-bp-thl-y := drivers/misc/mediatek/power_throttling/mtk_bp_thl.o
CFLAGS_drivers/misc/mediatek/power_throttling/mtk_bp_thl.o := $(POWER_THROTTLE_CFLAGS)

PBM_CFLAGS := $(POWER_THROTTLE_CFLAGS) -I$(DM)/drivers/misc/mediatek/pbm
obj-m += mtk-pbm.o
mtk-pbm-y := drivers/misc/mediatek/pbm/mtk_pbm.o
CFLAGS_drivers/misc/mediatek/pbm/mtk_pbm.o := $(PBM_CFLAGS)

FP_CFLAGS := -I$(DM)/drivers/input/fingerprint/tran_fp \
             -I$(DM)/drivers/gpu/drm/mediatek/mediatek_v2 \
             -I$(DM)/drivers/misc/mediatek/include
obj-m += tran-fp.o
tran-fp-y := drivers/input/fingerprint/tran_fp/tran_fp.o
CFLAGS_drivers/input/fingerprint/tran_fp/tran_fp.o := $(FP_CFLAGS)

JPEG_CFLAGS := -I$(DM)/drivers/dma-buf/heaps \
               -I$(DM)/drivers/iommu/arm/arm-smmu-v3 \
               -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
               -I$(DM)/drivers/misc/mediatek/mmdvfs \
               -I$(DM)/include/soc/mediatek \
               -DCONFIG_MTK_MMDVFS=1 \
               -DCONFIG_INTERCONNECT_MTK_MMQOS_COMMON=1
obj-m += jpeg-driver.o
jpeg-driver-y := drivers/misc/mediatek/jpeg/jpeg_drv.o \
                 drivers/misc/mediatek/jpeg/jpeg_dma_buf.o
CFLAGS_drivers/misc/mediatek/jpeg/jpeg_drv.o := $(JPEG_CFLAGS)
CFLAGS_drivers/misc/mediatek/jpeg/jpeg_dma_buf.o := $(JPEG_CFLAGS)

MTK_JPEG_CFLAGS := -I$(DM)/drivers/media/platform/mtk-jpeg \
                   -I$(DM)/drivers/misc/mediatek/mtk-interconnect \
                   -I$(DM)/drivers/iommu/arm/arm-smmu-v3
obj-m += mtk_jpeg.o
mtk_jpeg-y := drivers/media/platform/mtk-jpeg/mtk_jpeg_core.o \
              drivers/media/platform/mtk-jpeg/mtk_jpeg_dec_hw.o \
              drivers/media/platform/mtk-jpeg/mtk_jpeg_dec_parse.o \
              drivers/media/platform/mtk-jpeg/mtk_jpeg_enc_hw.o
CFLAGS_drivers/media/platform/mtk-jpeg/mtk_jpeg_core.o := $(MTK_JPEG_CFLAGS)
CFLAGS_drivers/media/platform/mtk-jpeg/mtk_jpeg_dec_hw.o := $(MTK_JPEG_CFLAGS)
CFLAGS_drivers/media/platform/mtk-jpeg/mtk_jpeg_dec_parse.o := $(MTK_JPEG_CFLAGS)
CFLAGS_drivers/media/platform/mtk-jpeg/mtk_jpeg_enc_hw.o := $(MTK_JPEG_CFLAGS)

MTK_RNDIS_CFLAGS := -I$(DM)/drivers/misc/mediatek/usb/usb_rndis \
                    -I$(DM)/drivers/misc/mediatek/rps \
                    -I$(srctree)/drivers/usb/gadget \
                    -I$(srctree)/drivers/usb/gadget/udc
obj-m += mtk_u_ether.o
mtk_u_ether-y := drivers/misc/mediatek/usb/usb_rndis/u_ether.o
CFLAGS_drivers/misc/mediatek/usb/usb_rndis/u_ether.o := $(MTK_RNDIS_CFLAGS)

obj-m += mtk_usb_f_rndis.o
mtk_usb_f_rndis-y := drivers/misc/mediatek/usb/usb_rndis/f_rndis.o \
                     drivers/misc/mediatek/usb/usb_rndis/rndis.o
CFLAGS_drivers/misc/mediatek/usb/usb_rndis/f_rndis.o := $(MTK_RNDIS_CFLAGS)
CFLAGS_drivers/misc/mediatek/usb/usb_rndis/rndis.o := $(MTK_RNDIS_CFLAGS)

ifeq ($(X6837_RPS_LEGACY_STUB),y)
CFLAGS_x6837_mtk_dbg_stubs.o += -DX6837_RPS_LEGACY_STUB
else
obj-m += rps_perf.o
rps_perf-y := drivers/misc/mediatek/rps/rps_perf.o
CFLAGS_drivers/misc/mediatek/rps/rps_perf.o := -I$(DM)/drivers/misc/mediatek/rps
endif

MDDP_CFLAGS := -I$(DM)/drivers/misc/mediatek/mddp/include \
               -I$(DM)/drivers/misc/mediatek/include/mt-plat \
               -I$(DM)/drivers/misc/mediatek/eccci
obj-m += mddp.o
mddp-y := drivers/misc/mediatek/mddp/ctrl/mddp_dev.o \
          drivers/misc/mediatek/mddp/ctrl/mddp_if.o \
          drivers/misc/mediatek/mddp/ctrl/mddp_ipc.o \
          drivers/misc/mediatek/mddp/ctrl/mddp_sm.o \
          drivers/misc/mediatek/mddp/ctrl/mddpwh_sm.o \
          drivers/misc/mediatek/mddp/filter/mddp_f_dev.o \
          drivers/misc/mediatek/mddp/filter/mddp_filter.o \
          drivers/misc/mediatek/mddp/usage/mddp_usage.o
CFLAGS_drivers/misc/mediatek/mddp/ctrl/mddp_dev.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/ctrl/mddp_if.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/ctrl/mddp_ipc.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/ctrl/mddp_sm.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/ctrl/mddpwh_sm.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/filter/mddp_f_dev.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/filter/mddp_filter.o := $(MDDP_CFLAGS)
CFLAGS_drivers/misc/mediatek/mddp/usage/mddp_usage.o := $(MDDP_CFLAGS)

# Camera imgsensor_isp6s and mainaf (X6837)
IMGSENSOR_CFLAGS := -I$(DM)/drivers/misc/mediatek/imgsensor/inc \
                    -I$(DM)/drivers/misc/mediatek/imgsensor/src/common/v1_1 \
                    -I$(DM)/drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw \
                    -I$(DM)/drivers/misc/mediatek/imgsensor/src/isp6s/camera_hw \
                    -I$(DM)/drivers/misc/mediatek/imgsensor/src/isp6s/seninf \
                    -I$(DM)/drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync \
                    -I$(DM)/drivers/i2c/busses \
                    -I$(KS)/drivers/thermal \
                    -DNO_I2C_MTK -DNO_CLK_METER -DSENINF_USE_RPM -DDFS_CTRL_BY_OPP \
                    -DSENINF_N3D_SUPPORT -DCONFIG_MTK_IMGSENSOR=1 \
                    -DS5KHM6SX_MIPI_RAW -DS5KGD2SP_MIPI_RAW -DMOT_BOGOTA_GC32E1_MIPI_RAW \
                    -DGC08A3_MIPI_RAW -DGC02M1_MIPI_RAW -DGC02M1MACRO_MIPI_RAW

obj-m += imgsensor_isp6s.o
imgsensor_isp6s-y := \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_hw.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_i2c.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_legacy.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_proc.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_pwr_seq.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/imgsensor_sensor_list.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/seninf_clk.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/seninf.o \
	drivers/misc/mediatek/imgsensor/src/isp6s/seninf/seninf_impl.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/n3d.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/n3d_clk.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/n3d_hw.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/vsync_recorder.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/frame-sync/frame_sync.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/frame-sync/frame_sync_algo.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/n3d_fsync/frame-sync/frame_monitor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw/imgsensor_cfg_table.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw/regulator/regulator.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw/regulator/x6837_ext_ldo.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw/gpio/gpio.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/camera_hw/mclk/mclk.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/s5khm6sx_mipi_raw/s5khm6sxmipiraw_Sensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/s5kgd2sp_mipi_raw/s5kgd2spmipiraw_Sensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/mot_bogota_gc32e1_mipi_raw/mot_bogota_gc32e1mipi_Sensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/mot_bogota_gc32e1_mipi_raw/mot_gc32e1_eeprom.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/gc08a3_mipi_raw/gc08a3mipi_Sensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/gc02m1_mipi_raw/gc02m1mipi_Sensor.o \
	drivers/misc/mediatek/imgsensor/src/common/v1_1/gc02m1macro_mipi_raw/gc02m1macromipi_Sensor.o

ccflags-y += $(IMGSENSOR_CFLAGS)

MAINAF_CFLAGS := -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/main/inc -DCONFIG_MTK_LENS=1
obj-m += mainaf.o
mainaf-y := \
	drivers/misc/mediatek/lens/vcm/proprietary/main/main_lens.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/fp5510e2af/FP5510E2AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/bu6424af/BU6424AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/bu6429af/BU6429AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/bu64748af/bu64748_function.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/bu64748af/bu64748af.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9714af/DW9714AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9800waf/DW9800WAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9814af/DW9814AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9718af/DW9718AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9718saf/DW9718SAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9718taf/DW9718TAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9719taf/DW9719TAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9763af/DW9763AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/dw9839af/DW9839AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/gt9764af/GT9764AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/lc898217af/LC898217AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/lc898217afa/LC898217AFA.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/lc898217afb/LC898217AFB.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/lc898217afc/LC898217AFC.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/lc898229af/LC898229AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/wv511aaf/WV511AAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/ak7371af/AK7371AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/ak7316af/AK7316AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/bu64253gwzaf/BU64253GWZAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/gt9768af/GT9768AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main/common/gt9772af/GT9772AF.o

$(foreach f,$(mainaf-y),$(eval CFLAGS_$(f) := $(MAINAF_CFLAGS)))

# ==============================================================================
# X678B Missing Functional Drivers (Reboot, Camera ISP/DIP/FDVT/EEPROM/Flash/AF,
# Audio BT-SCO/IPI/ADSP/SCP-Audio/Ultra, Security/Widevine/GZ, Peripherals/Perf)
# ==============================================================================

# 1. Reboot Mode & Core SoC / UART / PMU
obj-m += reboot-mode.o
reboot-mode-y := drivers/power/reset/reboot-mode.o

obj-m += syscon-reboot-mode.o
syscon-reboot-mode-y := drivers/power/reset/syscon-reboot-mode.o
CFLAGS_drivers/power/reset/syscon-reboot-mode.o := -I$(DM)/drivers/power/reset

obj-m += mtk-socinfo.o
mtk-socinfo-y := drivers/soc/mediatek/mtk-socinfo.o

obj-m += arm_dsu_pmu.o
arm_dsu_pmu-y := drivers/perf/arm_dsu_pmu.o

obj-m += 8250_mtk.o
8250_mtk-y := drivers/tty/serial/8250/8250_mtk.o
CFLAGS_drivers/tty/serial/8250/8250_mtk.o := -I$(KS)/drivers/tty/serial/8250

obj-m += mtk-pwm.o
mtk-pwm-y := drivers/misc/mediatek/pwm/mtk_pwm.o \
	drivers/misc/mediatek/pwm/pwm_v2/mtk_pwm_hal.o
MTK_PWM_CFLAGS := -I$(DM)/drivers/misc/mediatek/pwm/include -I$(DM)/drivers/misc/mediatek/pwm/pwm_v2/include
CFLAGS_drivers/misc/mediatek/pwm/mtk_pwm.o := $(MTK_PWM_CFLAGS)
CFLAGS_drivers/misc/mediatek/pwm/pwm_v2/mtk_pwm_hal.o := $(MTK_PWM_CFLAGS)

obj-m += mtk_irtx_pwm.o
mtk_irtx_pwm-y := drivers/misc/mediatek/irtx/mtk_irtx_pwm.o

# 2. Full Camera Stack (ISP 6s, QoS, DIP, FDVT, Camera Mem, EEPROM, OCP81375 Flashlight, AF Lenses)
CAMISP_CFLAGS := \
	-I$(DM)/drivers/misc/mediatek/mmp \
	-I$(DM)/drivers/misc/mediatek/cam_timesync \
	-I$(DM)/include/dt-bindings/memory \
	-I$(DM)/drivers/iommu \
	-I$(DM)/drivers/clk/mediatek \
	-I$(DM)/drivers/misc/mediatek/mtk-interconnect \
	-I$(DM)/drivers/misc/mediatek/smi \
	-I$(DM)/drivers/misc/mediatek/cameraisp/src/common \
	-I$(DM)/drivers/misc/mediatek/cameraisp/src/isp_6s \
	-I$(DM)/drivers/misc/mediatek/cameraisp/dip/isp_6s \
	-I$(DM)/drivers/misc/mediatek/cameraisp/fdvt/5.1/inc \
	-I$(DM)/drivers/misc/mediatek/mdp \
	-I$(DM)/drivers/misc/mediatek/cmdq/mailbox \
	-I$(DM)/drivers/dma-buf/heaps

obj-m += camera_mem.o
camera_mem-y := drivers/misc/mediatek/camera_mem/camera_mem.o
CFLAGS_drivers/misc/mediatek/camera_mem/camera_mem.o := $(CAMISP_CFLAGS)

obj-m += cam_qos.o
cam_qos-y := drivers/misc/mediatek/cameraisp/src/isp_6s/cam_qos.o
CFLAGS_drivers/misc/mediatek/cameraisp/src/isp_6s/cam_qos.o := $(CAMISP_CFLAGS)

obj-m += camera_isp.o
camera_isp-y := drivers/misc/mediatek/cameraisp/src/isp_6s/camera_isp.o
CFLAGS_drivers/misc/mediatek/cameraisp/src/isp_6s/camera_isp.o := $(CAMISP_CFLAGS)

obj-m += camera_dip_isp6s.o
camera_dip_isp6s-y := drivers/misc/mediatek/cameraisp/dip/isp_6s/camera_dip.o
CFLAGS_drivers/misc/mediatek/cameraisp/dip/isp_6s/camera_dip.o := $(CAMISP_CFLAGS)

obj-m += camera_fdvt_isp51.o
camera_fdvt_isp51-y := drivers/misc/mediatek/cameraisp/fdvt/5.1/camera_fdvt.o
CFLAGS_drivers/misc/mediatek/cameraisp/fdvt/5.1/camera_fdvt.o := $(CAMISP_CFLAGS)

obj-m += camera_rsc_isp60.o
camera_rsc_isp60-y := \
	drivers/misc/mediatek/cameraisp/rsc/engine_request.o \
	drivers/misc/mediatek/cameraisp/rsc/6781/camera_rsc.o
CFLAGS_drivers/misc/mediatek/cameraisp/rsc/engine_request.o := $(CAMISP_CFLAGS)
CFLAGS_drivers/misc/mediatek/cameraisp/rsc/6781/camera_rsc.o := $(CAMISP_CFLAGS)

CAMCAL_CFLAGS := \
	-I$(DM)/drivers/misc/mediatek/imgsensor/inc \
	-I$(DM)/drivers/misc/mediatek/cam_cal/inc \
	-I$(DM)/drivers/misc/mediatek/cam_cal/src/custom \
	-I$(DM)/drivers/misc/mediatek/cam_cal/src/common/v2
obj-m += camera_eeprom.o
camera_eeprom-y := \
	drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_driver.o \
	drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_i2c_common_driver.o \
	drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_utils.o \
	drivers/misc/mediatek/cam_cal/src/custom/eeprom_i2c_custom_driver.o \
	drivers/misc/mediatek/cam_cal/src/custom/cam_cal_list.o
CFLAGS_drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_driver.o := $(CAMCAL_CFLAGS)
CFLAGS_drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_i2c_common_driver.o := $(CAMCAL_CFLAGS)
CFLAGS_drivers/misc/mediatek/cam_cal/src/common/v2/eeprom_utils.o := $(CAMCAL_CFLAGS)
CFLAGS_drivers/misc/mediatek/cam_cal/src/custom/eeprom_i2c_custom_driver.o := $(CAMCAL_CFLAGS)
CFLAGS_drivers/misc/mediatek/cam_cal/src/custom/cam_cal_list.o := $(CAMCAL_CFLAGS)

obj-m += flashlights-ocp81375.o
flashlights-ocp81375-y := drivers/misc/mediatek/flashlight/flashlights-ocp81375.o
CFLAGS_drivers/misc/mediatek/flashlight/flashlights-ocp81375.o := \
	-I$(DM)/drivers/misc/mediatek/flashlight \
	-I$(DM)/drivers/misc/mediatek/power_throttling \
	-I$(DM)/drivers/misc/mediatek/pbm \
	-Wno-unused-result

MAIN2AF_CFLAGS := -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/main2/inc -DCONFIG_MTK_LENS=1
obj-m += main2af.o
main2af-y := \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/main2_lens.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/ak7371af/AK7371AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/ak7374af/AK7374AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/aw8601csraf/AW8601CSRAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/bu64748af/bu64748_function.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/bu64748af/bu64748af.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/dw9718taf/DW9718TAF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/gt9772af/GT9772AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/LC898212XDAF_F.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/LC89821x_STMV.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898217af/LC898217AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898217afa/LC898217AFA.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898217afb/LC898217AFB.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898217afc/LC898217AFC.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main2/common/mot_cancunf_dw9714af/MOT_CANCUNF_DW9714AF.o
$(foreach f,$(main2af-y),$(eval CFLAGS_$(f) := $(MAIN2AF_CFLAGS)))
CFLAGS_drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/LC898212XDAF_F.o += -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/inc
CFLAGS_drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/LC89821x_STMV.o += -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/main2/common/lc898212xdaf_f/inc

MAIN3AF_CFLAGS := -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/main3/inc -DCONFIG_MTK_LENS=1
obj-m += main3af.o
main3af-y := \
	drivers/misc/mediatek/lens/vcm/proprietary/main3/main3_lens.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main3/common/ak7371af/AK7371AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main3/common/bu24253af/BU24253AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/main3/common/gt9772af/GT9772AF.o
$(foreach f,$(main3af-y),$(eval CFLAGS_$(f) := $(MAIN3AF_CFLAGS)))

SUBAF_CFLAGS := -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/sub/inc -DCONFIG_MTK_LENS=1
obj-m += subaf.o
subaf-y := \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/sub_lens.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/ad5820af/AD5820AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/ad5823af/AD5823AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/ak7345af/AK7345AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/ak7371af/AK7371AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/bu6424af/BU6424AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/bu6429af/BU6429AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/dw9714af/DW9714AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/dw9718af/DW9718AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/dw9814af/DW9814AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/fm50af/FM50AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/lc898212af/LC898212AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/lc898214af/LC898214AF.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub/common/wv511aaf/WV511AAF.o
$(foreach f,$(subaf-y),$(eval CFLAGS_$(f) := $(SUBAF_CFLAGS)))

SUB2AF_CFLAGS := -I$(DM)/drivers/misc/mediatek/lens/vcm/proprietary/sub2/inc -DCONFIG_MTK_LENS=1
obj-m += sub2af.o
sub2af-y := \
	drivers/misc/mediatek/lens/vcm/proprietary/sub2/sub2_lens.o \
	drivers/misc/mediatek/lens/vcm/proprietary/sub2/common/ak7371af/AK7371AF.o
$(foreach f,$(sub2af-y),$(eval CFLAGS_$(f) := $(SUB2AF_CFLAGS)))

# 3. Audio BT-SCO & SCP Ultrasound / Audio IPI
obj-m += mtk-btcvsd.o
mtk-btcvsd-y := sound/soc/mediatek/common/mtk-btcvsd.o

AUDIO_SCP_CFLAGS := \
	-I$(DM)/drivers/misc/mediatek/audio_ipi/include \
	-I$(DM)/drivers/misc/mediatek/adsp/include \
	-I$(DM)/drivers/misc/mediatek/scp/include \
	-I$(DM)/drivers/misc/mediatek/scp/rv \
	-I$(DM)/sound/soc/mediatek/audio_scp \
	-I$(DM)/sound/soc/mediatek/common \
	-I$(DM)/sound/soc/mediatek/ultrasound/ultra_common \
	-I$(DM)/sound/soc/mediatek/ultrasound/ultra_scp \
	-I$(DM)/sound/soc/mediatek/ultrasound \
	-I$(DM)/drivers/misc/mediatek/aee \
	-I$(DM)/drivers/misc/mediatek/include/mt-plat \
	-DCONFIG_MTK_TINYSYS_SCP_SUPPORT=1

obj-m += mtk-scp-audiocommon.o
mtk-scp-audiocommon-y := \
	sound/soc/mediatek/audio_scp/audio_mbox.o \
	sound/soc/mediatek/audio_scp/scp_audio_ipi.o \
	sound/soc/mediatek/audio_scp/scp_audio_fs.o
CFLAGS_sound/soc/mediatek/audio_scp/audio_mbox.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/audio_scp/scp_audio_ipi.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/audio_scp/scp_audio_fs.o := $(AUDIO_SCP_CFLAGS)

obj-m += mtk-scp-ultra.o
mtk-scp-ultra-y := sound/soc/mediatek/ultrasound/ultra_common/mtk-scp-ultra.o
CFLAGS_sound/soc/mediatek/ultrasound/ultra_common/mtk-scp-ultra.o := $(AUDIO_SCP_CFLAGS)

obj-m += snd-soc-mtk-scp-ultra.o
snd-soc-mtk-scp-ultra-y := \
	sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-pcm.o \
	sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-mem-control.o \
	sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-platform-driver.o \
	sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-common.o \
	sound/soc/mediatek/ultrasound/ultra_scp/ultra_ipi.o
CFLAGS_sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-pcm.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-mem-control.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-platform-driver.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/ultrasound/ultra_scp/mtk-scp-ultra-common.o := $(AUDIO_SCP_CFLAGS)
CFLAGS_sound/soc/mediatek/ultrasound/ultra_scp/ultra_ipi.o := $(AUDIO_SCP_CFLAGS)

# 4. Security / DRM / Widevine / RNG / DevAPC / GPU QoS
obj-m += widevine_driver.o
widevine_driver-y := drivers/misc/mediatek/widevine_drm/widevine_driver.o
CFLAGS_drivers/misc/mediatek/widevine_drm/widevine_driver.o := -I$(DM)/drivers/dma-buf/heaps

obj-m += sec-rng.o
sec-rng-y := drivers/char/hw_random/sec-rng.o

obj-m += device-apc-common.o
device-apc-common-y := drivers/soc/mediatek/devapc/devapc-mtk-multi-ao.o

obj-m += device-apc-mt6789.o
device-apc-mt6789-y := drivers/soc/mediatek/devapc/devapc-mt6789.o

obj-m += mtk_gpu_qos.o
mtk_gpu_qos-y := drivers/gpu/mediatek/gpu_bm/gpu_bm.o
CFLAGS_drivers/gpu/mediatek/gpu_bm/gpu_bm.o := \
	-I$(DM)/drivers/misc/mediatek/sspm/v2 \
	-I$(DM)/drivers/misc/mediatek/qos \
	-I$(DM)/drivers/gpu/mediatek/gpufreq \
	-I$(DM)/drivers/gpu/mediatek/ged/include \
	-I$(DM)/drivers/gpu/mediatek \
	-DCONFIG_MTK_QOS_FRAMEWORK=1 -DCONFIG_MTK_TINYSYS_SSPM_V3=1 \
	-DMTK_QOS_FRAMEWORK -DMTK_SCMI

# 5. Camera Timesync (needed by camera_isp.ko)
obj-m += archcounter_timesync.o
archcounter_timesync-y := drivers/misc/mediatek/cam_timesync/archcounter_timesync.o

# 6. ADSP & Audio IPI & AudioDSP Common (needed by mtk-scp-audiocommon.ko & DSP audio)
ADSP_CFLAGS := \
	-I$(DM)/drivers/misc/mediatek/adsp \
	-I$(DM)/drivers/misc/mediatek/adsp/include \
	-I$(DM)/drivers/misc/mediatek/audio_ipi/include \
	-I$(DM)/drivers/misc/mediatek/scp/include \
	-I$(DM)/drivers/misc/mediatek/scp/rv \
	-I$(DM)/drivers/misc/mediatek/slbc \
	-I$(DM)/drivers/clk/mediatek \
	-I$(DM)/drivers/misc/mediatek/aee/aed \
	-I$(DM)/sound/soc/mediatek/audio_scp \
	-I$(DM)/sound/soc/mediatek/audio_dsp \
	-I$(DM)/sound/soc/mediatek/common \
	-DCONFIG_MTK_TINYSYS_SCP_SUPPORT=1 \
	-DCONFIG_MTK_AUDIODSP_SUPPORT=1 \
	-DCONFIG_MTK_SCP_AUDIO=1

obj-m += adsp.o
adsp-y := \
	drivers/misc/mediatek/adsp/adsp_core.o \
	drivers/misc/mediatek/adsp/adsp_fs.o \
	drivers/misc/mediatek/adsp/adsp_semaphore.o \
	drivers/misc/mediatek/adsp/adsp_logger.o \
	drivers/misc/mediatek/adsp/adsp_feature_table.o \
	drivers/misc/mediatek/adsp/adsp_timesync.o \
	drivers/misc/mediatek/adsp/adsp_awake.o \
	drivers/misc/mediatek/adsp/adsp_reserved_mem.o \
	drivers/misc/mediatek/adsp/adsp_platform_wrap.o \
	drivers/misc/mediatek/adsp/adsp_mbox.o \
	drivers/misc/mediatek/adsp/adsp_platform_driver.o \
	drivers/misc/mediatek/adsp/adsp_excep.o \
	drivers/misc/mediatek/adsp/adsp_qos.o \
	drivers/misc/mediatek/adsp/adsp_bus_monitor.o \
	drivers/misc/mediatek/adsp/adsp_ipic.o \
	drivers/misc/mediatek/adsp/adsp_dbg_dump.o \
	drivers/misc/mediatek/adsp/adsp_dbg.o
$(foreach f,$(adsp-y),$(eval CFLAGS_$(f) := $(ADSP_CFLAGS)))

obj-m += audio_ipi.o
audio_ipi-y := \
	drivers/misc/mediatek/audio_ipi/common/audio_ipi.o \
	drivers/misc/mediatek/audio_ipi/common/audio_task_manager.o \
	drivers/misc/mediatek/audio_ipi/common/audio_messenger_ipi.o \
	drivers/misc/mediatek/audio_ipi/common/audio_ipi_queue.o \
	drivers/misc/mediatek/audio_ipi/common/adsp_ipi_queue.o \
	drivers/misc/mediatek/audio_ipi/common/audio_ipi_dma.o \
	drivers/misc/mediatek/audio_ipi/common/audio_ringbuf.o \
	drivers/misc/mediatek/audio_ipi/common/audio_ipi_platform_common.o \
	drivers/misc/mediatek/audio_ipi/v4/audio_ipi_platform.o
$(foreach f,$(audio_ipi-y),$(eval CFLAGS_$(f) := $(ADSP_CFLAGS)))

obj-m += snd-soc-audiodsp-common.o
snd-soc-audiodsp-common-y := \
	sound/soc/mediatek/audio_dsp/audio_buf.o \
	sound/soc/mediatek/audio_dsp/mtk-dsp-dai.o \
	sound/soc/mediatek/audio_dsp/mtk-dsp-pcm.o \
	sound/soc/mediatek/audio_dsp/mtk-dsp-common.o \
	sound/soc/mediatek/audio_dsp/mtk-dsp-platform-driver.o \
	sound/soc/mediatek/audio_dsp/mtk-dsp-mem-control.o
$(foreach f,$(snd-soc-audiodsp-common-y),$(eval CFLAGS_$(f) := $(ADSP_CFLAGS)))

# 7. GenieZone / MTEE Trusty Hypervisor Modules
GZ_CFLAGS := \
	-I$(DM)/drivers/misc/mediatek/geniezone \
	-I$(DM)/drivers/misc/mediatek/geniezone/include \
	-I$(DM)/drivers/misc/mediatek/geniezone/public \
	-I$(DM)/drivers/misc/mediatek/trusted_mem/public \
	-I$(DM)/drivers/misc/mediatek/trusted_mem/ssmr \
	-I$(DM)/drivers/dma-buf/heaps \
	-DCONFIG_MTK_ENABLE_GENIEZONE=1 \
	-DCONFIG_MTK_GZ_MAIN=1 \
	-DCONFIG_MTK_GZ_TZ_SYSTEM=1 \
	-DCONFIG_MTK_GZ_IRQ=1 \
	-DCONFIG_MTK_GZ_VIRTIO=1 \
	-DCONFIG_MTK_GZ_VIRTIO_IPC=1 \
	-DCONFIG_MTK_GZ_LOG=1

obj-m += gz_trusty_mod.o
gz_trusty_mod-y := \
	drivers/misc/mediatek/geniezone/gz-trusty/trusty.o \
	drivers/misc/mediatek/geniezone/gz-trusty/smcnr-table.o
$(foreach f,$(gz_trusty_mod-y),$(eval CFLAGS_$(f) := $(GZ_CFLAGS)))

obj-m += gz_irq_mod.o
gz_irq_mod-y := drivers/misc/mediatek/geniezone/gz-trusty/trusty-irq.o
CFLAGS_drivers/misc/mediatek/geniezone/gz-trusty/trusty-irq.o := $(GZ_CFLAGS)

obj-m += gz_virtio_mod.o
gz_virtio_mod-y := \
	drivers/misc/mediatek/geniezone/gz-trusty/trusty-virtio.o \
	drivers/misc/mediatek/geniezone/gz-trusty/trusty-mem.o
$(foreach f,$(gz_virtio_mod-y),$(eval CFLAGS_$(f) := $(GZ_CFLAGS)))

obj-m += gz_ipc_mod.o
gz_ipc_mod-y := drivers/misc/mediatek/geniezone/gz-trusty/trusty-ipc.o
CFLAGS_drivers/misc/mediatek/geniezone/gz-trusty/trusty-ipc.o := $(GZ_CFLAGS)

obj-m += gz_log_mod.o
gz_log_mod-y := drivers/misc/mediatek/geniezone/gz-trusty/gz-log.o
CFLAGS_drivers/misc/mediatek/geniezone/gz-trusty/gz-log.o := $(GZ_CFLAGS)

obj-m += gz_tz_system.o
gz_tz_system-y := \
	drivers/misc/mediatek/geniezone/tz_system.o \
	drivers/misc/mediatek/geniezone/mtee-kree/tz_mmap.o \
	drivers/misc/mediatek/geniezone/mtee-kree/kree_mem.o
$(foreach f,$(gz_tz_system-y),$(eval CFLAGS_$(f) := $(GZ_CFLAGS)))

obj-m += gz_main_mod.o
gz_main_mod-y := \
	drivers/misc/mediatek/geniezone/gz_main.o \
	drivers/misc/mediatek/geniezone/mtee_ut/gz_ut.o \
	drivers/misc/mediatek/geniezone/mtee_ut/gz_shmem_ut.o \
	drivers/misc/mediatek/geniezone/mtee_ut/gz_vreg_ut.o
$(foreach f,$(gz_main_mod-y),$(eval CFLAGS_$(f) := $(GZ_CFLAGS)))

obj-m += mtk_dcm.o
mtk_dcm-y := drivers/misc/mediatek/dcm/mtk_dcm.o
CFLAGS_drivers/misc/mediatek/dcm/mtk_dcm.o := -I$(DM)/drivers/misc/mediatek/dcm/include

obj-m += mt6789_dcm.o
mt6789_dcm-y := \
	drivers/misc/mediatek/dcm/mt6789_dcm_internal.o \
	drivers/misc/mediatek/dcm/mt6789_dcm_autogen.o
CFLAGS_drivers/misc/mediatek/dcm/mt6789_dcm_internal.o := -I$(DM)/drivers/misc/mediatek/dcm/include
CFLAGS_drivers/misc/mediatek/dcm/mt6789_dcm_autogen.o := -I$(DM)/drivers/misc/mediatek/dcm/include


