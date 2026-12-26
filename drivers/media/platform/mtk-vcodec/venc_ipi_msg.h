/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2016 MediaTek Inc.
 * Author: Jungchang Tsao <jungchang.tsao@mediatek.com>
 *         Daniel Hsiao <daniel.hsiao@mediatek.com>
 *         Tiffany Lin <tiffany.lin@mediatek.com>
 */

#ifndef _VENC_IPI_MSG_H_
#define _VENC_IPI_MSG_H_

#include <linux/videodev2.h>
#include "vcodec_ipi_msg.h"

#define MTK_MAX_ENC_CODECS_SUPPORT       (64)
#define VENC_MAX_FB_NUM              VIDEO_MAX_FRAME
#define VENC_MAX_BS_NUM              VIDEO_MAX_FRAME
#define VENC_CONFIG_LENGTH               (2048)

/**
 * enum venc_ipi_msg_id - message id between AP and VCU
 * (ipi stands for inter-processor interrupt)
 * @AP_IPIMSG_ENC_XXX:          AP to VCU cmd message id
 * @VCU_IPIMSG_ENC_XXX_DONE:    VCU ack AP cmd message id
 */
enum venc_ipi_msg_id {
	AP_IPIMSG_ENC_INIT = AP_IPIMSG_VENC_SEND_BASE,
	AP_IPIMSG_ENC_SET_PARAM,
	AP_IPIMSG_ENC_ENCODE,
	AP_IPIMSG_ENC_DEINIT,
	AP_IPIMSG_ENC_QUERY_CAP,
	/** ipi with no driver inst **/
	AP_IPIMSG_ENC_BACKUP = AP_IPIMSG_VENC_SEND_BASE + IPIMSG_NO_INST_OFFSET,
	AP_IPIMSG_ENC_PWR_CTRL,
	AP_IPIMSG_ENC_RESUME,
	AP_IPIMSG_ENC_SET_CONFIG,

	VCU_IPIMSG_ENC_INIT_DONE = VCU_IPIMSG_VENC_ACK_BASE,
	VCU_IPIMSG_ENC_SET_PARAM_DONE,
	VCU_IPIMSG_ENC_ENCODE_DONE,
	VCU_IPIMSG_ENC_DEINIT_DONE,
	VCU_IPIMSG_ENC_QUERY_CAP_DONE,
	VCU_IPIMSG_ENC_TRACE,
	/** ack for ipi with no driver inst **/
	VCU_IPIMSG_ENC_BACKUP_DONE = VCU_IPIMSG_VENC_ACK_BASE + IPIMSG_NO_INST_OFFSET,
	VCU_IPIMSG_ENC_PWR_CTRL_DONE,
	VCU_IPIMSG_ENC_RESUME_DONE,
	VCU_IPIMSG_ENC_SET_CONFIG_DONE,

	VCU_IPIMSG_ENC_POWER_ON = VCU_IPIMSG_VENC_SEND_BASE,
	VCU_IPIMSG_ENC_POWER_OFF,
	VCU_IPIMSG_ENC_PUT_BUFFER,
	VCU_IPIMSG_ENC_MEM_ALLOC,
	VCU_IPIMSG_ENC_MEM_FREE,
	VCU_IPIMSG_ENC_WAIT_ISR,
	VCU_IPIMSG_ENC_CHECK_CODEC_ID,
	VCU_IPIMSG_ENC_GET_BS_BUFFER,
	VCU_IPIMSG_ENC_SMI_BUS_DUMP,

	AP_IPIMSG_ENC_POWER_ON_DONE = AP_IPIMSG_VENC_ACK_BASE,
	AP_IPIMSG_ENC_POWER_OFF_DONE,
	AP_IPIMSG_ENC_PUT_BUFFER_DONE,
	AP_IPIMSG_ENC_MEM_ALLOC_DONE,
	AP_IPIMSG_ENC_MEM_FREE_DONE,
	AP_IPIMSG_ENC_WAIT_ISR_DONE,
	AP_IPIMSG_ENC_CHECK_CODEC_ID_DONE,
	AP_IPIMSG_ENC_GET_BS_BUFFER_DONE,
	AP_IPIMSG_ENC_SMI_BUS_DUMP_DONE,

	VCU_ASYNCIPIMSG_ENC_PUT_FRAME_BUFFER = VCU_IPIMSG_VENC_SEND_ASYNC_BASE
};

/* enum venc_get_param_type - The type of set parameter used in
 *                            venc_if_get_param()
 * GET_PARAM_VENC_CAP_SUPPORTED_FORMATS: get codec supported format capability
 * GET_PARAM_VENC_CAP_FRAME_SIZES:
 *         get codec supported frame size & alignment info
 */
enum venc_get_param_type {
	GET_PARAM_VENC_CAP_SUPPORTED_FORMATS,
	GET_PARAM_VENC_CAP_FRAME_SIZES,
	GET_PARAM_VENC_CAP_COMMON,
	/** only for kernel **/
	GET_PARAM_FREE_BUFFERS,
	GET_PARAM_ROI_RC_QP,
	GET_PARAM_RESOLUTION_CHANGE,
	GET_PARAM_VENC_PWR_CTRL,
	GET_PARAM_VENC_HW_TIME,
	GET_PARAM_VENC_VCU_VPUD_LOG
};

/*
 * enum venc_set_param_type - The type of set parameter used in
 *                                                    venc_if_set_param()
 * (VCU related: If you change the order, you must also update the VCU codes.)
 * @VENC_SET_PARAM_ENC: set encoder parameters
 * @VENC_SET_PARAM_FORCE_INTRA: force an intra frame
 * @VENC_SET_PARAM_ADJUST_BITRATE: adjust bitrate (in bps)
 * @VENC_SET_PARAM_ADJUST_FRAMERATE: set frame rate
 * @VENC_SET_PARAM_GOP_SIZE: set IDR interval
 * @VENC_SET_PARAM_INTRA_PERIOD: set I frame interval
 * @VENC_SET_PARAM_SKIP_FRAME: set H264 skip one frame
 * @VENC_SET_PARAM_PREPEND_HEADER: set H264 prepend SPS/PPS before IDR
 * @VENC_SET_PARAM_TS_MODE: set VP8 temporal scalability mode
 * @VENC_SET_PARAM_SCENARIO: set encoder scenario mode for different RC control
 * @VENC_SET_PARAM_NONREFP: set encoder non reference P period
 */
enum venc_set_param_type {
	VENC_SET_PARAM_ENC,
	VENC_SET_PARAM_FORCE_INTRA,
	VENC_SET_PARAM_ADJUST_BITRATE,
	VENC_SET_PARAM_ADJUST_FRAMERATE,
	VENC_SET_PARAM_GOP_SIZE,
	VENC_SET_PARAM_INTRA_PERIOD,
	VENC_SET_PARAM_SKIP_FRAME,
	VENC_SET_PARAM_PREPEND_HEADER,
	VENC_SET_PARAM_TS_MODE,
	VENC_SET_PARAM_SCENARIO,
	VENC_SET_PARAM_NONREFP,
	VENC_SET_PARAM_DETECTED_FRAMERATE,
	VENC_SET_PARAM_RFS_ON,
	VENC_SET_PARAM_PREPEND_SPSPPS_TO_IDR,
	VENC_SET_PARAM_OPERATION_RATE,
	VENC_SET_PARAM_BITRATE_MODE,
	VENC_SET_PARAM_ROI_ON,
	VENC_SET_PARAM_HEIF_GRID_SIZE,
	VENC_SET_PARAM_COLOR_DESC,
	VENC_SET_PARAM_SEC_MODE,
	VENC_SET_PARAM_TSVC,
	VENC_SET_PARAM_NONREFPFREQ,
	VENC_SET_PARAM_ADJUST_MAX_QP,
	VENC_SET_PARAM_ADJUST_MIN_QP,
	VENC_SET_PARAM_ADJUST_I_P_QP_DELTA,
	VENC_SET_PARAM_ADJUST_FRAME_LEVEL_QP,
	VENC_SET_PARAM_ENABLE_HIGHQUALITY,
	VENC_SET_PARAM_ENABLE_DUMMY_NAL,
	VENC_SET_PARAM_PROPERTY,
	VENC_SET_PARAM_VCP_LOG_INFO,
	VENC_SET_PARAM_ADJUST_QP_CONTROL_MODE,
	VENC_SET_PARAM_TEMPORAL_LAYER_CNT,
	VENC_SET_PARAM_RELEASE_SLB,
	VENC_SET_PARAM_VCU_VPUD_LOG,
	VENC_SET_PARAM_ENABLE_LOW_LATENCY_WFD,
	VENC_SET_PARAM_MMDVFS,
	VENC_SET_PARAM_SLICE_CNT,
	VENC_SET_PARAM_VISUAL_QUALITY,
	VENC_SET_PARAM_INIT_QP,
	VENC_SET_PARAM_FRAME_QP_RANGE,
	VENC_SET_PARAM_ADJUST_CHROMQA_QP,
	VENC_SET_PARAM_MBRC_TKSPD,
	VENC_SET_PARAM_CONFIG,
	VENC_SET_PARAM_ADAB_INFO,
	VENC_SET_PARAM_I_FRM_SZ_CTRL,
	VENC_SET_PARAM_COMPATIBILITY_OPTION,
	VENC_SET_PARAM_TIMING_INFO,
	VENC_SET_PARAM_THERMAL_THROTTLE,
};

#define VENC_MSG_AP_SEND_PREFIX	\
	__u32 msg_id;	\
	__u32 vcu_inst_addr

#ifndef CONFIG_64BIT
#define VENC_MSG_PREFIX	\
	__u32 msg_id;	\
	__s32 status;	\
	union {	\
		__u64 ap_inst_addr_64;		\
		__u32 ap_inst_addr;	\
	}
#else
#define VENC_MSG_PREFIX	\
	__u32 msg_id;	\
	__s32 status;	\
	__u64 ap_inst_addr
#endif

/**
 * struct venc_ap_ipi_msg_init - AP to VCU init cmd structure
 * @msg_id:     message id (AP_IPIMSG_XXX_ENC_INIT)
 * @reserved:   reserved for future use. vcu is running in 32bit. Without
 *              this reserved field, if kernel run in 64bit. this struct size
 *              will be different between kernel and vcu
 * @venc_inst:  AP encoder instance
 *              (struct venc_vp8_inst/venc_h264_inst *)
 */
struct venc_ap_ipi_msg_init {
	VENC_MSG_PREFIX;
};

/**
 * struct venc_ap_ipi_query_cap - for AP_IPIMSG_ENC_QUERY_CAP
 * @msg_id        : AP_IPIMSG_ENC_QUERY_CAP
 * @id      : query capability type
 * @vdec_inst     : AP query data address
 */
struct venc_ap_ipi_query_cap {
	__u32 msg_id;
	__u32 id;
	__u64 ap_data_addr;
	__u64 ap_inst_addr;
};

/**
 * struct venc_vcu_ipi_query_cap_ack - for VCU_IPIMSG_ENC_QUERY_CAP_ACK
 * @msg_id      : VCU_IPIMSG_ENC_QUERY_CAP_ACK
 * @status      : VCU execution result
 * @ap_data_addr   : AP query data address
 * @vcu_data_addr  : VCU query data address
 */
struct venc_vcu_ipi_query_cap_ack {
	VENC_MSG_PREFIX;
	__u32 id;
	__u32 reserved;
	__u64 ap_data_addr;
	__u64 vcu_data_addr;
};

/**
 * struct venc_ap_ipi_msg_set_param - AP to VCU set_param cmd structure
 * @msg_id:     message id (AP_IPIMSG_XXX_ENC_SET_PARAM)
 * @vcu_inst_addr:      VCU encoder instance addr
 *                      (struct venc_vp8_vsi/venc_h264_vsi *)
 * @param_id:   parameter id (venc_set_param_type)
 * @data_item:  number of items in the data array
 * @data[8]:    data array to store the set parameters
 */
struct venc_ap_ipi_msg_set_param {
	VENC_MSG_AP_SEND_PREFIX;
	__u32 param_id;
	__u32 data_item;
	__u32 data[8];
};

/**
 * struct venc_ap_ipi_msg_enc - AP to VCU enc cmd structure
 * @msg_id:     message id (AP_IPIMSG_XXX_ENC_ENCODE)
 * @vcu_inst_addr:      VCU encoder instance addr
 *                      (struct venc_vp8_vsi/venc_h264_vsi *)
 * @bs_mode:    bitstream mode for h264
 *              (H264_BS_MODE_SPS/H264_BS_MODE_PPS/H264_BS_MODE_FRAME)
 * @input_addr: pointer to input image buffer plane
 * @input_size: image buffer size
 * @bs_addr:    pointer to output bit stream buffer
 * @bs_size:    bit stream buffer size
 * @fb_num_planes:      image buffer plane number
 */
struct venc_ap_ipi_msg_enc {
	VENC_MSG_AP_SEND_PREFIX;
	__u32 input_addr[3];
	__u32 input_size[3];
	__u32 bs_addr;
	__u32 bs_size;
	__u32 data_offset[3];
	__u8 fb_num_planes;
	__u8 bs_mode;
	__u16 reserved1;
	__u32 reserved2;
	__u32 sec_mem_handle;
};

/**
 * struct venc_ap_ipi_msg_deinit - AP to VCU deinit cmd structure
 * @msg_id:     message id (AP_IPIMSG_XXX_ENC_DEINIT)
 * @vcu_inst_addr:      VCU encoder instance addr
 *                      (struct venc_vp8_vsi/venc_h264_vsi *)
 */
struct venc_ap_ipi_msg_deinit {
	VENC_MSG_AP_SEND_PREFIX;
};

/**
 * enum venc_ipi_msg_status - VCU ack AP cmd status
 */
enum venc_ipi_msg_status {
	VENC_IPI_MSG_STATUS_OK,
	VENC_IPI_MSG_STATUS_FAIL,
};

/**
 * struct venc_ap_ipi_msg_common - AP to VCU cmd common structure
 * @msg_id:     message id (AP_IPIMSG_ENC_XXX)
 * @vcu_inst_addr:      VCU encoder instance addr
 *                      (struct venc_vp8_vsi/venc_h264_vsi *)
 */
struct venc_ap_ipi_msg_common {
	VENC_MSG_AP_SEND_PREFIX;
};

/**
 * struct venc_ap_ipi_msg_common - AP to VCU cmd common structure for instance independent
 * @msg_id:     message id (AP_IPIMSG_ENC_XXX)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 */
struct venc_ap_ipi_msg_indp {
	VENC_MSG_PREFIX;
};

/**
 * struct venc_vcu_ipi_msg_common - VCU ack AP cmd common structure
 * @msg_id:     message id (VCU_IPIMSG_XXX_DONE)
 * @status:     cmd status (venc_ipi_msg_status, carries hw id when lock/unlock)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 */
struct venc_vcu_ipi_msg_common {
	VENC_MSG_PREFIX;
	__s32 codec_id;
};

/**
 * struct venc_vcu_ipi_msg_trace - VCU ack AP cmd trace structure
 * @msg_id:     message id (VCU_IPIMSG_XXX_DONE)
 * @status:     cmd status (venc_ipi_msg_status, carries hw id when lock/unlock)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 */
struct venc_vcu_ipi_msg_trace {
	VENC_MSG_PREFIX;
	__u32 trace_id;
	__u32 flag;
};

/**
 * struct venc_vcu_ipi_msg_init - VCU ack AP init cmd structure
 * @msg_id:     message id (VCU_IPIMSG_XXX_ENC_SET_PARAM_DONE)
 * @status:     cmd status (venc_ipi_msg_status)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 * @vcu_inst_addr:      VCU encoder instance addr
 *                      (struct venc_vp8_vsi/venc_h264_vsi *)
 * @reserved:   reserved for future use. vcu is running in 32bit. Without
 *              this reserved field, if kernel run in 64bit. this struct size
 *              will be different between kernel and vcu
 */
struct venc_vcu_ipi_msg_init {
	VENC_MSG_PREFIX;
	__u64 vcu_inst_addr;
};

/**
 * struct venc_vcu_ipi_msg_set_param - VCU ack AP set_param cmd structure
 * @msg_id:     message id (VCU_IPIMSG_XXX_ENC_SET_PARAM_DONE)
 * @status:     cmd status (venc_ipi_msg_status)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 * @param_id:   parameter id (venc_set_param_type)
 * @data_item:  number of items in the data array
 * @data[6]:    data array to store the return result
 */
struct venc_vcu_ipi_msg_set_param {
	VENC_MSG_PREFIX;
	__u32 param_id;
	__u32 data_item;
	__u32 data[6];
};

/**
 * enum venc_ipi_msg_enc_state - Type of encode state
 * VEN_IPI_MSG_ENC_STATE_FRAME: one frame being encoded
 * VEN_IPI_MSG_ENC_STATE_PART:  bit stream buffer full
 * VEN_IPI_MSG_ENC_STATE_SKIP:  encoded skip frame
 * VEN_IPI_MSG_ENC_STATE_ERROR: encounter error
 */
enum venc_ipi_msg_enc_state {
	VEN_IPI_MSG_ENC_STATE_FRAME,
	VEN_IPI_MSG_ENC_STATE_PART,
	VEN_IPI_MSG_ENC_STATE_SKIP,
	VEN_IPI_MSG_ENC_STATE_ERROR,
};

/**
 * struct venc_vcu_ipi_msg_enc - VCU ack AP enc cmd structure
 * @msg_id:     message id (VCU_IPIMSG_XXX_ENC_ENCODE_DONE)
 * @status:     cmd status (venc_ipi_msg_status)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 * @state:      encode state (venc_ipi_msg_enc_state)
 * @is_key_frm: whether the encoded frame is key frame
 * @bs_size:    encoded bitstream size
 * @reserved:   reserved for future use. vcu is running in 32bit. Without
 *              this reserved field, if kernel run in 64bit. this struct size
 *              will be different between kernel and vcu
 */
struct venc_vcu_ipi_msg_enc {
	VENC_MSG_PREFIX;
	__u32 state;
	__u32 is_key_frm;
	__u32 bs_size;
};

/**
 * struct venc_vcu_ipi_msg_deinit - VCU ack AP deinit cmd structure
 * @msg_id:   message id (VCU_IPIMSG_XXX_ENC_DEINIT_DONE)
 * @status:   cmd status (venc_ipi_msg_status)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 */
struct venc_vcu_ipi_msg_deinit {
	VENC_MSG_PREFIX;
};

/**
 * struct venc_vcu_ipi_msg_waitisr - VCU to AP wait isr cmd structure
 * @msg_id:   message id (VCU_IPIMSG_XXX_ENC_DEINIT_DONE)
 * @status:   cmd status (venc_ipi_msg_status)
 * @venc_inst:  AP encoder instance (struct venc_vp8_inst/venc_h264_inst *)
 * @irq_status: encoder irq status
 * @timeout: 1 indicate encode timeout, 0 indicate no error
 */
struct venc_vcu_ipi_msg_waitisr {
	VENC_MSG_PREFIX;
	__u32 irq_status;
	__u32 timeout;
};

struct venc_vcu_ipi_msg_get_bs {
	VENC_MSG_PREFIX;
	__u64 bs_addr;
	__u32 bs_size;
	__s16 bs_fd;
};

/**
 * struct venc_vcu_ipi_mem_op -VCU/AP bi-direction memory operation cmd structure
 * @msg_id:   message id (VCU_IPIMSG_XXX_ENC_DEINIT_DONE)
 * @status:   cmd status (venc_ipi_msg_status)
 * @venc_inst:	AP encoder instance (struct venc_inst *)
 * @struct vcodec_mem_obj: encoder memories
 */
struct venc_vcu_ipi_mem_op {
	VENC_MSG_PREFIX;
	struct vcodec_mem_obj mem;
	__u32 vcp_addr[2];
};

/**
 * struct venc_ap_ipi_pwr_ctrl -VCU/AP bi-direction smi power contrl operation cmd structure
 * @msg_id:   message id (VCU_IPIMSG_XXX_ENC_DEINIT_DONE)
 * @status:   cmd status (venc_ipi_msg_status)
 * @venc_inst:	AP encoder instance (struct venc_inst *)
 * @struct vcodec_mem_obj: encoder memories
 */
struct venc_ap_ipi_pwr_ctrl {
	VENC_MSG_PREFIX;
#ifndef CONFIG_64BIT
	union {
		__u64 ap_data_addr_64;
		__u32 ap_data_addr;
	};
#else
	__u64 ap_data_addr;
#endif
	struct mtk_smi_pwr_ctrl_info info;
};

/*
 * struct venc_vcu_config - Structure for encoder configuration
 *                               AP-W/R : AP is writer/reader on this item
 *                               VCU-W/R: VCU is write/reader on this item
 * @input_fourcc: input fourcc
 * @bitrate: target bitrate (in bps)
 * @pic_w: picture width. Picture size is visible stream resolution, in pixels,
 *         to be used for display purposes; must be smaller or equal to buffer
 *         size.
 * @pic_h: picture height
 * @buf_w: buffer width. Buffer size is stream resolution in pixels aligned to
 *         hardware requirements.
 * @buf_h: buffer height
 * @gop_size: group of picture size (idr frame)
 * @intra_period: intra frame period
 * @framerate: frame rate in fps
 * @profile: as specified in standard
 * @level: as specified in standard
 * @wfd: WFD mode 1:on, 0:off
 */
/*
 * Stock 5.10 v3avpud ABI layout for struct venc_vcu_config (0x000..0x0db).
 * Verified against stock vendor_dlkm mtk-vcodec-enc-v1.ko disassembly.
 */
struct venc_vcu_config {
	__u32 input_fourcc;			/* 0x00 */
	__u32 bitrate;				/* 0x04 */
	__u32 pic_w;				/* 0x08 */
	__u32 pic_h;				/* 0x0c */
	__u32 buf_w;				/* 0x10 */
	__u32 buf_h;				/* 0x14 */
	__u32 gop_size;				/* 0x18 */
	__u32 intra_period;			/* 0x1c */
	__u32 framerate;			/* 0x20 */
	__u32 profile;				/* 0x24 */
	__u32 level;				/* 0x28 */
	__u32 wfd;				/* 0x2c */
	__u32 operationrate;			/* 0x30 */
	__u32 scenario;				/* 0x34 */
	__u32 prependheader;			/* 0x38 */
	__u32 bitratemode;			/* 0x3c */
	__u32 roi_rc_qp;			/* 0x40 */
	__u32 roion;				/* 0x44 */
	__u32 heif_grid_size;			/* 0x48 */
	struct v4l2_mtk_color_desc_510 color_desc; /* 0x4c..0x8f (0x44 B) */
	__u32 resolutionChange;			/* 0x90 */
	__u32 max_w;				/* 0x94 */
	__u32 max_h;				/* 0x98 */
	__u32 num_b_frame;			/* 0x9c */
	__u32 slbc_ready;			/* 0xa0 */
	__u32 i_qp;				/* 0xa4 */
	__u32 p_qp;				/* 0xa8 */
	__u32 b_qp;				/* 0xac */
	__u32 svp_mode;				/* 0xb0 */
	__u32 svp_is_hal_secure_handle;		/* 0xb4 */
	__u32 tsvc;				/* 0xb8 */
	__u32 max_qp;				/* 0xbc */
	__u32 min_qp;				/* 0xc0 */
	__u32 i_p_qp_delta;			/* 0xc4 */
	__u32 qp_control_mode;			/* 0xc8 */
	__u32 frame_level_qp;			/* 0xcc */
	__s32 highquality;			/* 0xd0 */
	__u32 dummynal;				/* 0xd4 */
	__u32 lowlatencywfd;			/* 0xd8 */
};

/**
 * enum venc_bs_mode - for bs_mode argument in venc_bs_mode
 */
enum venc_bs_mode {
	VENC_BS_MODE_SPS = 0,
	VENC_BS_MODE_PPS,
	VENC_BS_MODE_SEQ_HDR,
	VENC_BS_MODE_FRAME,
	VENC_BS_MODE_FRAME_FINAL,
	VENC_BS_MODE_THREAD_EXIT,
	VENC_BS_MODE_MAX
};

/**
 * struct venc_info - encode information
 * @bs_dma		: Input bit-stream buffer dma address
 * @bs_fd           : Input bit-stream buffer dmabuf fd
 * @fb_dma		    : Y frame buffer dma address
 * @fb_fd           : Y frame buffer dmabuf fd
 * @venc_bs_va		: VDEC bitstream buffer struct virtual address
 * @venc_fb_va		: VDEC frame buffer struct virtual address
 * @fb_num_planes	: frame buffer plane count
 * @reserved		: reserved variable for 64bit align
 */
struct venc_info {
	__u64 bs_dma;				/* +0x00 (vsi 0x810) */
	__u64 bs_fd;				/* +0x08 (vsi 0x818) */
	__u64 fb_dma[VIDEO_MAX_PLANES];		/* +0x10 (vsi 0x820) */
	__u64 fb_fd[VIDEO_MAX_PLANES];		/* +0x50 (vsi 0x860) */
	__u64 venc_bs_va;			/* +0x90 (vsi 0x8a0) */
	__u64 venc_fb_va;			/* +0x98 (vsi 0x8a8) */
	__u32 fb_num_planes;			/* +0xa0 (vsi 0x8b0) */
	__u32 index;				/* +0xa4 (vsi 0x8b4) */
	__u64 timestamp;			/* +0xa8 (vsi 0x8b8) */
	__u32 reserved[2];			/* +0xb0 (vsi 0x8c0) */
};

/**
 * struct ring_input_list - ring input buffer list
 * @venc_bs_va_list   : bitstream buffer arrary
 * @venc_fb_va_list   : frame buffer arrary
 * @read_idx  : read index
 * @write_idx : write index
 * @count     : buffer count in list
 */
struct ring_input_list {
	__u64 venc_bs_va_list[VENC_MAX_FB_NUM];	/* +0x000 (vsi 0x100) */
	__u64 venc_fb_va_list[VENC_MAX_FB_NUM];	/* +0x200 (vsi 0x300) */
	__u32 bs_size[VENC_MAX_FB_NUM];		/* +0x400 (vsi 0x500) */
	__u32 is_key_frm[VENC_MAX_FB_NUM];	/* +0x500 (vsi 0x600) */
	__s32 read_idx;				/* +0x600 (vsi 0x700) */
	__s32 write_idx;			/* +0x604 (vsi 0x704) */
	__s32 count;				/* +0x608 (vsi 0x708) */
	__s32 reserved;				/* +0x60c (vsi 0x70c) */
	__s32 is_last_slice[VENC_MAX_FB_NUM];	/* +0x610 (vsi 0x710) */
};

/*
 * struct venc_vsi - Structure for VCU driver control and info share
 *                        AP-W/R : AP is writer/reader on this item
 *                        VCU-W/R: VCU is write/reader on this item
 * Aligned to stock 5.10 v3avpud ABI (mtk-vcodec-enc-v1.ko).
 */
struct venc_vsi {
	struct venc_vcu_config config;		/* 0x000..0x0db */
	__u32  sizeimage[VIDEO_MAX_PLANES];	/* 0x0dc..0x0fb */
	__u32  pad_fc;				/* 0x0fc */
	struct ring_input_list list_free;	/* 0x100..0x80f */
	struct venc_info       venc;		/* 0x810..0x8c7 */
	__u32  sync_mode;			/* 0x8c8 */
	__u32  pad_8cc;				/* 0x8cc */
	__u64  meta_addr;			/* 0x8d0 */
	__u32  meta_size;			/* 0x8d8 */
	__u32  meta_offset;			/* 0x8dc */
	__u64  qpmap_addr;			/* 0x8e0 */
	__u32  qpmap_size;			/* 0x8e8 */
	__u32  pad_8ec;				/* 0x8ec */
};

struct venc_common_vsi {
	__u8 config_data[VENC_CONFIG_LENGTH];
	struct mtk_tf_info tf_info;
	struct mtk_vio_info vio_info;
};

#endif /* _VENC_IPI_MSG_H_ */
