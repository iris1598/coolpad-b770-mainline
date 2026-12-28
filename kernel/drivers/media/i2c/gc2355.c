// SPDX-License-Identifier: GPL-2.0
/*
 * A V4L2 driver for GalaxyCore GC2355 2MP raw Bayer camera sensor.
 *
 * Copyright (C) 2026 Coolpad B770 Mainline Port
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/units.h>

#include <media/v4l2-cci.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-mediabus.h>

#define GC2355_CHIP_ID			0x2355

#define GC2355_REG_EXPOSURE		CCI_REG16(0x03)
#define GC2355_REG_VBLANK		CCI_REG16(0x07)
#define GC2355_REG_ANALOG_MODE1		CCI_REG8(0x17)
#define GC2355_ANALOG_MODE1_BASE	0x14
#define GC2355_ANALOG_MODE1_HFLIP	BIT(0)
#define GC2355_ANALOG_MODE1_VFLIP	BIT(1)
#define GC2355_REG_CROP_Y		CCI_REG16(0x91)
#define GC2355_REG_CROP_X		CCI_REG16(0x93)
#define GC2355_REG_GLOBAL_GAIN_H	CCI_REG8(0xb1)
#define GC2355_REG_GLOBAL_GAIN_L	CCI_REG8(0xb2)
#define GC2355_REG_ANALOG_GAIN		CCI_REG8(0xb6)
#define GC2355_REG_CHIP_ID		CCI_REG16(0xf0)
#define GC2355_REG_PAGE_SELECT		CCI_REG8(0xfe)

#define GC2355_REG_P3_CSI2_MODE		CCI_REG8(0x10)

#define GC2355_XCLK_FREQ		23880000
#define GC2355_LINK_FREQ_420MHZ		420000000LL
#define GC2355_PIXEL_RATE		84000000ULL

#define GC2355_NATIVE_WIDTH		1616U
#define GC2355_NATIVE_HEIGHT		1216U
#define GC2355_ACTIVE_WIDTH		1600U
#define GC2355_ACTIVE_HEIGHT		1200U

#define GC2355_HTS			2252U
#define GC2355_VTS_DEF			1243U
#define GC2355_VTS_BASE			1225U /* VTS = reg_07_08 + 1225 */
#define GC2355_VTS_MAX			(0x1fff + GC2355_VTS_BASE)
#define GC2355_EXPOSURE_MIN		1
#define GC2355_EXPOSURE_MARGIN		4
#define GC2355_EXPOSURE_STEP		1

#define GC2355_GAIN_MIN			64
#define GC2355_GAIN_MAX			384
#define GC2355_GAIN_STEP		1

static const char * const gc2355_supply_names[] = {
	"iovdd",
	"avdd",
	"dvdd",
};

#define GC2355_NUM_SUPPLIES		ARRAY_SIZE(gc2355_supply_names)

static const s64 gc2355_link_freq_menu[] = {
	GC2355_LINK_FREQ_420MHZ,
};

static const struct cci_reg_sequence gc2355_reset_regs[] = {
	{ CCI_REG8(0xfe), 0x80 },
	{ CCI_REG8(0xfe), 0x80 },
	{ CCI_REG8(0xfe), 0x80 },
};

static const struct cci_reg_sequence gc2355_1600x1200_regs[] = {
	{ CCI_REG8(0xf2), 0x00 },
	{ CCI_REG8(0xf6), 0x00 },
	{ CCI_REG8(0xf7), 0x19 },
	{ CCI_REG8(0xf8), 0x06 },
	{ CCI_REG8(0xf9), 0x0e },
	{ CCI_REG8(0xfa), 0x00 },
	{ CCI_REG8(0xfc), 0x06 },
	{ CCI_REG8(0xfe), 0x00 },
	/* Analog & timing */
	{ CCI_REG8(0x03), 0x07 },
	{ CCI_REG8(0x04), 0xd0 },
	{ CCI_REG8(0x05), 0x03 },
	{ CCI_REG8(0x06), 0x4c },
	{ CCI_REG8(0x07), 0x00 },
	{ CCI_REG8(0x08), 0x12 },
	{ CCI_REG8(0x0a), 0x00 },
	{ CCI_REG8(0x0c), 0x04 },
	{ CCI_REG8(0x0d), 0x04 },
	{ CCI_REG8(0x0e), 0xc0 },
	{ CCI_REG8(0x0f), 0x06 },
	{ CCI_REG8(0x10), 0x50 },
	{ CCI_REG8(0x17), 0x14 },
	{ CCI_REG8(0x19), 0x0b },
	{ CCI_REG8(0x1b), 0x48 },
	{ CCI_REG8(0x1c), 0x12 },
	{ CCI_REG8(0x1d), 0x10 },
	{ CCI_REG8(0x1e), 0xbc },
	{ CCI_REG8(0x1f), 0xc9 },
	{ CCI_REG8(0x20), 0x71 },
	{ CCI_REG8(0x21), 0x20 },
	{ CCI_REG8(0x22), 0xa0 },
	{ CCI_REG8(0x23), 0x51 },
	{ CCI_REG8(0x24), 0x19 },
	{ CCI_REG8(0x27), 0x20 },
	{ CCI_REG8(0x28), 0x00 },
	{ CCI_REG8(0x2b), 0x80 },
	{ CCI_REG8(0x2c), 0x38 },
	{ CCI_REG8(0x2e), 0x16 },
	{ CCI_REG8(0x2f), 0x14 },
	{ CCI_REG8(0x30), 0x00 },
	{ CCI_REG8(0x31), 0x01 },
	{ CCI_REG8(0x32), 0x02 },
	{ CCI_REG8(0x33), 0x03 },
	{ CCI_REG8(0x34), 0x07 },
	{ CCI_REG8(0x35), 0x0b },
	{ CCI_REG8(0x36), 0x0f },
	/* MIPI Page 3 */
	{ CCI_REG8(0xfe), 0x03 },
	{ CCI_REG8(0x10), 0x80 },
	{ CCI_REG8(0x01), 0x83 },
	{ CCI_REG8(0x22), 0x05 },
	{ CCI_REG8(0x23), 0x30 },
	{ CCI_REG8(0x25), 0x15 },
	{ CCI_REG8(0x29), 0x06 },
	{ CCI_REG8(0x02), 0x00 },
	{ CCI_REG8(0x03), 0x90 },
	{ CCI_REG8(0x04), 0x01 },
	{ CCI_REG8(0x05), 0x00 },
	{ CCI_REG8(0x06), 0xa2 },
	{ CCI_REG8(0x11), 0x2b },
	{ CCI_REG8(0x12), 0xd0 },
	{ CCI_REG8(0x13), 0x07 },
	{ CCI_REG8(0x15), 0x60 },
	{ CCI_REG8(0x21), 0x10 },
	{ CCI_REG8(0x24), 0x02 },
	{ CCI_REG8(0x26), 0x08 },
	{ CCI_REG8(0x27), 0x06 },
	{ CCI_REG8(0x2a), 0x0a },
	{ CCI_REG8(0x2b), 0x08 },
	{ CCI_REG8(0x40), 0x00 },
	{ CCI_REG8(0x41), 0x00 },
	{ CCI_REG8(0x42), 0x40 },
	{ CCI_REG8(0x43), 0x06 },
	/* Back to Page 0: gain, crop, dark */
	{ CCI_REG8(0xfe), 0x00 },
	{ CCI_REG8(0xb0), 0x50 },
	{ CCI_REG8(0xb1), 0x01 },
	{ CCI_REG8(0xb2), 0x00 },
	{ CCI_REG8(0xb3), 0x40 },
	{ CCI_REG8(0xb4), 0x40 },
	{ CCI_REG8(0xb5), 0x40 },
	{ CCI_REG8(0xb6), 0x00 },
	{ CCI_REG8(0x92), 0x02 },
	{ CCI_REG8(0x94), 0x00 },
	{ CCI_REG8(0x95), 0x04 },
	{ CCI_REG8(0x96), 0xb0 },
	{ CCI_REG8(0x97), 0x06 },
	{ CCI_REG8(0x98), 0x40 },
	{ CCI_REG8(0x18), 0x02 },
	{ CCI_REG8(0x1a), 0x01 },
	{ CCI_REG8(0x40), 0x42 },
	{ CCI_REG8(0x41), 0x00 },
	{ CCI_REG8(0x44), 0x00 },
	{ CCI_REG8(0x45), 0x00 },
	{ CCI_REG8(0x46), 0x00 },
	{ CCI_REG8(0x47), 0x00 },
	{ CCI_REG8(0x48), 0x00 },
	{ CCI_REG8(0x49), 0x00 },
	{ CCI_REG8(0x4a), 0x00 },
	{ CCI_REG8(0x4b), 0x00 },
	{ CCI_REG8(0x4e), 0x3c },
	{ CCI_REG8(0x4f), 0x00 },
	{ CCI_REG8(0x5e), 0x00 },
	{ CCI_REG8(0x66), 0x20 },
	{ CCI_REG8(0x6a), 0x02 },
	{ CCI_REG8(0x6b), 0x02 },
	{ CCI_REG8(0x6c), 0x02 },
	{ CCI_REG8(0x6d), 0x02 },
	{ CCI_REG8(0x6e), 0x02 },
	{ CCI_REG8(0x6f), 0x02 },
	{ CCI_REG8(0x70), 0x02 },
	{ CCI_REG8(0x71), 0x02 },
	{ CCI_REG8(0x87), 0x03 },
	{ CCI_REG8(0xe0), 0xe7 },
	{ CCI_REG8(0xe3), 0xc0 },
};

struct gc2355_ctrls {
	struct v4l2_ctrl_handler handler;
	struct v4l2_ctrl *pixel_rate;
	struct v4l2_ctrl *link_freq;
	struct v4l2_ctrl *hblank;
	struct v4l2_ctrl *vblank;
	struct v4l2_ctrl *exposure;
	struct v4l2_ctrl *gain;
	struct v4l2_ctrl *hflip;
	struct v4l2_ctrl *vflip;
};

struct gc2355 {
	struct v4l2_subdev sd;
	struct media_pad pad;

	struct regmap *regmap;
	struct clk *xclk;

	struct gpio_desc *powerdown_gpio;
	struct gpio_desc *reset_gpio;
	struct regulator_bulk_data supplies[GC2355_NUM_SUPPLIES];

	struct gc2355_ctrls ctrls;
};

static inline struct gc2355 *to_gc2355(struct v4l2_subdev *_sd)
{
	return container_of(_sd, struct gc2355, sd);
}

static inline struct v4l2_subdev *gc2355_ctrl_to_sd(struct v4l2_ctrl *ctrl)
{
	return &container_of(ctrl->handler, struct gc2355,
			     ctrls.handler)->sd;
}

static const u32 gc2355_mbus_codes[] = {
	MEDIA_BUS_FMT_SRGGB10_1X10,
};

static void gc2355_update_pad_format(struct v4l2_mbus_framefmt *fmt, u32 code)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(gc2355_mbus_codes); i++) {
		if (gc2355_mbus_codes[i] == code)
			break;
	}
	if (i >= ARRAY_SIZE(gc2355_mbus_codes))
		code = gc2355_mbus_codes[0];

	fmt->code = code;
	fmt->width = GC2355_ACTIVE_WIDTH;
	fmt->height = GC2355_ACTIVE_HEIGHT;
	fmt->field = V4L2_FIELD_NONE;
	fmt->colorspace = V4L2_COLORSPACE_RAW;
	fmt->ycbcr_enc = V4L2_YCBCR_ENC_DEFAULT;
	fmt->quantization = V4L2_QUANTIZATION_FULL_RANGE;
	fmt->xfer_func = V4L2_XFER_FUNC_NONE;
}

static int gc2355_init_state(struct v4l2_subdev *sd,
			     struct v4l2_subdev_state *state)
{
	struct v4l2_mbus_framefmt *format;
	struct v4l2_rect *crop;

	format = v4l2_subdev_state_get_format(state, 0);
	gc2355_update_pad_format(format, gc2355_mbus_codes[0]);

	crop = v4l2_subdev_state_get_crop(state, 0);
	crop->left = 0;
	crop->top = 2;
	crop->width = GC2355_ACTIVE_WIDTH;
	crop->height = GC2355_ACTIVE_HEIGHT;

	return 0;
}

static int gc2355_get_selection(struct v4l2_subdev *sd,
				struct v4l2_subdev_state *sd_state,
				struct v4l2_subdev_selection *sel)
{
	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
		sel->r = *v4l2_subdev_state_get_crop(sd_state, 0);
		return 0;
	case V4L2_SEL_TGT_NATIVE_SIZE:
	case V4L2_SEL_TGT_CROP_BOUNDS:
		sel->r.left = 0;
		sel->r.top = 0;
		sel->r.width = GC2355_NATIVE_WIDTH;
		sel->r.height = GC2355_NATIVE_HEIGHT;
		return 0;
	case V4L2_SEL_TGT_CROP_DEFAULT:
		sel->r.left = 0;
		sel->r.top = 2;
		sel->r.width = GC2355_ACTIVE_WIDTH;
		sel->r.height = GC2355_ACTIVE_HEIGHT;
		return 0;
	}

	return -EINVAL;
}

static int gc2355_enum_mbus_code(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->index >= ARRAY_SIZE(gc2355_mbus_codes))
		return -EINVAL;

	code->code = gc2355_mbus_codes[code->index];
	return 0;
}

static int gc2355_enum_frame_size(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *sd_state,
				  struct v4l2_subdev_frame_size_enum *fse)
{
	unsigned int i;

	if (fse->index > 0)
		return -EINVAL;

	for (i = 0; i < ARRAY_SIZE(gc2355_mbus_codes); i++) {
		if (gc2355_mbus_codes[i] == fse->code)
			break;
	}
	if (i >= ARRAY_SIZE(gc2355_mbus_codes))
		return -EINVAL;

	fse->min_width = GC2355_ACTIVE_WIDTH;
	fse->max_width = GC2355_ACTIVE_WIDTH;
	fse->min_height = GC2355_ACTIVE_HEIGHT;
	fse->max_height = GC2355_ACTIVE_HEIGHT;

	return 0;
}

static int gc2355_set_pad_format(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *sd_state,
				 struct v4l2_subdev_format *fmt)
{
	struct v4l2_mbus_framefmt *framefmt;

	gc2355_update_pad_format(&fmt->format, fmt->format.code);
	framefmt = v4l2_subdev_state_get_format(sd_state, fmt->pad);
	*framefmt = fmt->format;

	return 0;
}

static int gc2355_enable_streams(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *state, u32 pad,
				 u64 streams_mask)
{
	struct gc2355 *gc2355 = to_gc2355(sd);
	struct i2c_client *client = v4l2_get_subdevdata(&gc2355->sd);
	int ret;

	ret = pm_runtime_resume_and_get(&client->dev);
	if (ret < 0)
		return ret;

	ret = cci_multi_reg_write(gc2355->regmap, gc2355_reset_regs,
				  ARRAY_SIZE(gc2355_reset_regs), NULL);
	if (ret) {
		dev_err(&client->dev, "failed to soft-reset sensor: %d\n", ret);
		goto err_rpm_put;
	}

	usleep_range(2000, 3000);

	ret = cci_multi_reg_write(gc2355->regmap, gc2355_1600x1200_regs,
				  ARRAY_SIZE(gc2355_1600x1200_regs), NULL);
	if (ret) {
		dev_err(&client->dev, "failed to write mode regs: %d\n", ret);
		goto err_rpm_put;
	}

	ret = __v4l2_ctrl_handler_setup(&gc2355->ctrls.handler);
	if (ret) {
		dev_err(&client->dev, "failed to apply controls: %d\n", ret);
		goto err_rpm_put;
	}

	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x03, &ret);
	cci_write(gc2355->regmap, GC2355_REG_P3_CSI2_MODE, 0x90, &ret);
	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
	if (ret) {
		dev_err(&client->dev, "failed to start stream: %d\n", ret);
		goto err_rpm_put;
	}

	return 0;

err_rpm_put:
	pm_runtime_put_autosuspend(&client->dev);
	return ret;
}

static int gc2355_disable_streams(struct v4l2_subdev *sd,
				  struct v4l2_subdev_state *state, u32 pad,
				  u64 streams_mask)
{
	struct gc2355 *gc2355 = to_gc2355(sd);
	struct i2c_client *client = v4l2_get_subdevdata(&gc2355->sd);
	int ret = 0;

	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x03, &ret);
	cci_write(gc2355->regmap, GC2355_REG_P3_CSI2_MODE, 0x80, &ret);
	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
	if (ret)
		dev_err(&client->dev, "failed to stop stream: %d\n", ret);

	pm_runtime_put_autosuspend(&client->dev);

	return ret;
}

static int gc2355_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct gc2355 *gc2355 = to_gc2355(sd);
	int ret;

	ret = regulator_bulk_enable(GC2355_NUM_SUPPLIES, gc2355->supplies);
	if (ret) {
		dev_err(dev, "failed to enable regulators: %d\n", ret);
		return ret;
	}

	usleep_range(5000, 6000);
	gpiod_set_value_cansleep(gc2355->powerdown_gpio, 1);
	gpiod_set_value_cansleep(gc2355->reset_gpio, 0);
	usleep_range(1000, 2000);

	ret = clk_prepare_enable(gc2355->xclk);
	if (ret) {
		dev_err(dev, "failed to enable clock: %d\n", ret);
		goto err_reg_off;
	}

	usleep_range(5000, 6000);
	gpiod_set_value_cansleep(gc2355->powerdown_gpio, 0);
	usleep_range(5000, 6000);

	return 0;

err_reg_off:
	gpiod_set_value_cansleep(gc2355->powerdown_gpio, 1);
	regulator_bulk_disable(GC2355_NUM_SUPPLIES, gc2355->supplies);
	return ret;
}

static int gc2355_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct gc2355 *gc2355 = to_gc2355(sd);

	gpiod_set_value_cansleep(gc2355->powerdown_gpio, 1);
	gpiod_set_value_cansleep(gc2355->reset_gpio, 1);
	clk_disable_unprepare(gc2355->xclk);
	regulator_bulk_disable(GC2355_NUM_SUPPLIES, gc2355->supplies);

	return 0;
}

static int gc2355_identify_module(struct gc2355 *gc2355)
{
	struct i2c_client *client = v4l2_get_subdevdata(&gc2355->sd);
	u64 chip_id;
	int ret;

	ret = cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, NULL);
	if (ret)
		return ret;

	ret = cci_read(gc2355->regmap, GC2355_REG_CHIP_ID, &chip_id, NULL);
	if (ret) {
		dev_err(&client->dev, "failed to read chip id (%d)\n", ret);
		return ret;
	}

	if (chip_id != GC2355_CHIP_ID) {
		dev_err(&client->dev, "chip id mismatch: 0x%04x != 0x%04llx\n",
			GC2355_CHIP_ID, chip_id);
		return -ENXIO;
	}

	return 0;
}

static int gc2355_set_gain(struct gc2355 *gc2355, u32 gain)
{
	u32 analog_gain, pre_gain;
	int ret = 0;

	if (gain < 88) {
		analog_gain = 0;
		pre_gain = gain;
	} else if (gain < 122) {
		analog_gain = 1;
		pre_gain = (gain * 64) / 88;
	} else if (gain < 168) {
		analog_gain = 2;
		pre_gain = (gain * 64) / 122;
	} else {
		analog_gain = 3;
		pre_gain = (gain * 64) / 168;
	}

	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
	cci_write(gc2355->regmap, GC2355_REG_ANALOG_GAIN, analog_gain, &ret);
	cci_write(gc2355->regmap, GC2355_REG_GLOBAL_GAIN_H, pre_gain >> 6, &ret);
	cci_write(gc2355->regmap, GC2355_REG_GLOBAL_GAIN_L,
		  (pre_gain << 2) & 0xfc, &ret);

	return ret;
}

static int gc2355_set_hvflip(struct gc2355 *gc2355)
{
	u8 mode = GC2355_ANALOG_MODE1_BASE;
	u8 hflip = gc2355->ctrls.hflip->val ? 1 : 0;
	u8 vflip = gc2355->ctrls.vflip->val ? 1 : 0;
	int ret = 0;

	if (hflip)
		mode |= GC2355_ANALOG_MODE1_HFLIP;
	if (vflip)
		mode |= GC2355_ANALOG_MODE1_VFLIP;

	cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
	cci_write(gc2355->regmap, GC2355_REG_ANALOG_MODE1, mode, &ret);
	cci_write(gc2355->regmap, GC2355_REG_CROP_Y, 2 + vflip, &ret);
	cci_write(gc2355->regmap, GC2355_REG_CROP_X, hflip, &ret);

	return ret;
}

static int gc2355_s_ctrl(struct v4l2_ctrl *ctrl)
{
	struct v4l2_subdev *sd = gc2355_ctrl_to_sd(ctrl);
	struct i2c_client *client = v4l2_get_subdevdata(sd);
	struct gc2355 *gc2355 = to_gc2355(sd);
	s64 exposure_max;
	int ret = 0;

	if (ctrl->id == V4L2_CID_VBLANK) {
		exposure_max = GC2355_ACTIVE_HEIGHT + ctrl->val -
			       GC2355_EXPOSURE_MARGIN;
		__v4l2_ctrl_modify_range(gc2355->ctrls.exposure,
					 GC2355_EXPOSURE_MIN,
					 exposure_max, GC2355_EXPOSURE_STEP,
					 exposure_max);
	}

	if (!pm_runtime_get_if_in_use(&client->dev))
		return 0;

	switch (ctrl->id) {
	case V4L2_CID_VBLANK:
		cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
		cci_write(gc2355->regmap, GC2355_REG_VBLANK,
			  (GC2355_ACTIVE_HEIGHT + ctrl->val) - GC2355_VTS_BASE,
			  &ret);
		break;
	case V4L2_CID_EXPOSURE:
		cci_write(gc2355->regmap, GC2355_REG_PAGE_SELECT, 0x00, &ret);
		cci_write(gc2355->regmap, GC2355_REG_EXPOSURE, ctrl->val, &ret);
		break;
	case V4L2_CID_ANALOGUE_GAIN:
		ret = gc2355_set_gain(gc2355, ctrl->val);
		break;
	case V4L2_CID_HFLIP:
	case V4L2_CID_VFLIP:
		ret = gc2355_set_hvflip(gc2355);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	pm_runtime_put_autosuspend(&client->dev);

	return ret;
}

static const struct v4l2_ctrl_ops gc2355_ctrl_ops = {
	.s_ctrl = gc2355_s_ctrl,
};

static int gc2355_init_controls(struct gc2355 *gc2355)
{
	struct i2c_client *client = v4l2_get_subdevdata(&gc2355->sd);
	const struct v4l2_ctrl_ops *ops = &gc2355_ctrl_ops;
	struct gc2355_ctrls *ctrls = &gc2355->ctrls;
	struct v4l2_ctrl_handler *hdl = &ctrls->handler;
	struct v4l2_fwnode_device_properties props;
	u32 vblank_min = GC2355_VTS_DEF - GC2355_ACTIVE_HEIGHT;
	u32 vblank_max = GC2355_VTS_MAX - GC2355_ACTIVE_HEIGHT;
	u32 hblank = GC2355_HTS - GC2355_ACTIVE_WIDTH;
	u32 exposure_max = GC2355_VTS_DEF - GC2355_EXPOSURE_MARGIN;
	int ret;

	ret = v4l2_ctrl_handler_init(hdl, 10);
	if (ret)
		return ret;

	ctrls->pixel_rate = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_PIXEL_RATE,
					      GC2355_PIXEL_RATE,
					      GC2355_PIXEL_RATE, 1,
					      GC2355_PIXEL_RATE);
	if (ctrls->pixel_rate)
		ctrls->pixel_rate->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	ctrls->link_freq = v4l2_ctrl_new_int_menu(hdl, ops, V4L2_CID_LINK_FREQ,
						  ARRAY_SIZE(gc2355_link_freq_menu) - 1,
						  0, gc2355_link_freq_menu);
	if (ctrls->link_freq)
		ctrls->link_freq->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	ctrls->hblank = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_HBLANK,
					  hblank, hblank, 1, hblank);
	if (ctrls->hblank)
		ctrls->hblank->flags |= V4L2_CTRL_FLAG_READ_ONLY;

	ctrls->vblank = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_VBLANK,
					  vblank_min, vblank_max, 1, vblank_min);

	ctrls->exposure = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_EXPOSURE,
					    GC2355_EXPOSURE_MIN, exposure_max,
					    GC2355_EXPOSURE_STEP,
					    exposure_max);

	ctrls->gain = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_ANALOGUE_GAIN,
					GC2355_GAIN_MIN, GC2355_GAIN_MAX,
					GC2355_GAIN_STEP, GC2355_GAIN_MIN);

	ctrls->hflip = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_HFLIP, 0, 1, 1, 0);
	ctrls->vflip = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_VFLIP, 0, 1, 1, 0);

	if (hdl->error) {
		ret = hdl->error;
		dev_err(&client->dev, "control init failed (%d)\n", ret);
		goto error;
	}

	ret = v4l2_fwnode_device_parse(&client->dev, &props);
	if (ret)
		goto error;

	ret = v4l2_ctrl_new_fwnode_properties(hdl, ops, &props);
	if (ret)
		goto error;

	gc2355->sd.ctrl_handler = hdl;

	return 0;

error:
	v4l2_ctrl_handler_free(hdl);
	return ret;
}

static const struct v4l2_subdev_video_ops gc2355_video_ops = {
	.s_stream = v4l2_subdev_s_stream_helper,
};

static const struct v4l2_subdev_pad_ops gc2355_pad_ops = {
	.enum_mbus_code = gc2355_enum_mbus_code,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = gc2355_set_pad_format,
	.get_selection = gc2355_get_selection,
	.enum_frame_size = gc2355_enum_frame_size,
	.enable_streams = gc2355_enable_streams,
	.disable_streams = gc2355_disable_streams,
};

static const struct v4l2_subdev_ops gc2355_subdev_ops = {
	.video = &gc2355_video_ops,
	.pad = &gc2355_pad_ops,
};

static const struct v4l2_subdev_internal_ops gc2355_subdev_internal_ops = {
	.init_state = gc2355_init_state,
};

static int gc2355_check_hwcfg(struct device *dev)
{
	struct fwnode_handle *endpoint;
	struct v4l2_fwnode_endpoint ep_cfg = {
		.bus_type = V4L2_MBUS_CSI2_DPHY
	};
	int ret = 0;

	endpoint = fwnode_graph_get_next_endpoint(dev_fwnode(dev), NULL);
	if (!endpoint) {
		dev_err(dev, "endpoint node not found\n");
		return -EINVAL;
	}

	ret = v4l2_fwnode_endpoint_alloc_parse(endpoint, &ep_cfg);
	fwnode_handle_put(endpoint);
	if (ret) {
		dev_err(dev, "could not parse endpoint\n");
		return ret;
	}

	if (ep_cfg.bus.mipi_csi2.num_data_lanes != 1) {
		dev_err(dev, "only 1 MIPI data lane is supported\n");
		ret = -EINVAL;
		goto out;
	}

	if (!ep_cfg.nr_of_link_frequencies ||
	    ep_cfg.link_frequencies[0] != GC2355_LINK_FREQ_420MHZ) {
		dev_err(dev, "link frequency 420 MHz is required\n");
		ret = -EINVAL;
	}

out:
	v4l2_fwnode_endpoint_free(&ep_cfg);
	return ret;
}

static int gc2355_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct gc2355 *gc2355;
	unsigned long xclk_freq;
	unsigned int i;
	int ret;

	gc2355 = devm_kzalloc(dev, sizeof(*gc2355), GFP_KERNEL);
	if (!gc2355)
		return -ENOMEM;

	v4l2_i2c_subdev_init(&gc2355->sd, client, &gc2355_subdev_ops);
	gc2355->sd.internal_ops = &gc2355_subdev_internal_ops;

	ret = gc2355_check_hwcfg(dev);
	if (ret)
		return ret;

	gc2355->xclk = devm_v4l2_sensor_clk_get(dev, NULL);
	if (IS_ERR(gc2355->xclk))
		return dev_err_probe(dev, PTR_ERR(gc2355->xclk),
				     "failed to get xclk\n");

	clk_set_rate(gc2355->xclk, GC2355_XCLK_FREQ);
	xclk_freq = clk_get_rate(gc2355->xclk);
	if (xclk_freq < 23000000 || xclk_freq > 25000000) {
		dev_err(dev, "xclk frequency not supported: %lu Hz\n",
			xclk_freq);
		return -EINVAL;
	}

	for (i = 0; i < GC2355_NUM_SUPPLIES; i++)
		gc2355->supplies[i].supply = gc2355_supply_names[i];

	ret = devm_regulator_bulk_get(dev, GC2355_NUM_SUPPLIES,
				      gc2355->supplies);
	if (ret)
		return dev_err_probe(dev, ret, "failed to get regulators\n");

	gc2355->powerdown_gpio = devm_gpiod_get_optional(dev, "powerdown",
							 GPIOD_OUT_HIGH);
	if (IS_ERR(gc2355->powerdown_gpio))
		return dev_err_probe(dev, PTR_ERR(gc2355->powerdown_gpio),
				     "failed to get powerdown gpio\n");

	gc2355->reset_gpio = devm_gpiod_get_optional(dev, "reset",
						     GPIOD_OUT_HIGH);
	if (IS_ERR(gc2355->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(gc2355->reset_gpio),
				     "failed to get reset gpio\n");

	gc2355->regmap = devm_cci_regmap_init_i2c(client, 8);
	if (IS_ERR(gc2355->regmap))
		return dev_err_probe(dev, PTR_ERR(gc2355->regmap),
				     "failed to init cci regmap\n");

	ret = gc2355_power_on(dev);
	if (ret)
		return ret;

	ret = gc2355_identify_module(gc2355);
	if (ret)
		goto err_power_off;

	ret = gc2355_init_controls(gc2355);
	if (ret)
		goto err_power_off;

	gc2355->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	gc2355->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	gc2355->pad.flags = MEDIA_PAD_FL_SOURCE;

	ret = media_entity_pads_init(&gc2355->sd.entity, 1, &gc2355->pad);
	if (ret) {
		dev_err(dev, "failed to init entity pads: %d\n", ret);
		goto err_handler_free;
	}

	gc2355->sd.state_lock = gc2355->ctrls.handler.lock;
	ret = v4l2_subdev_init_finalize(&gc2355->sd);
	if (ret < 0) {
		dev_err(dev, "subdev init error: %d\n", ret);
		goto err_media_entity;
	}

	pm_runtime_set_active(dev);
	pm_runtime_get_noresume(dev);
	pm_runtime_enable(dev);

	pm_runtime_set_autosuspend_delay(dev, 1000);
	pm_runtime_use_autosuspend(dev);
	pm_runtime_put_autosuspend(dev);

	ret = v4l2_async_register_subdev_sensor(&gc2355->sd);
	if (ret < 0) {
		dev_err(dev, "failed to register sensor subdev: %d\n", ret);
		goto err_subdev_cleanup;
	}

	dev_info(dev, "GalaxyCore GC2355 sensor probed (xclk=%lu Hz)\n",
		 xclk_freq);

	return 0;

err_subdev_cleanup:
	v4l2_subdev_cleanup(&gc2355->sd);
	pm_runtime_disable(dev);
	pm_runtime_set_suspended(dev);
err_media_entity:
	media_entity_cleanup(&gc2355->sd.entity);
err_handler_free:
	v4l2_ctrl_handler_free(&gc2355->ctrls.handler);
err_power_off:
	gc2355_power_off(dev);
	return ret;
}

static void gc2355_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct gc2355 *gc2355 = to_gc2355(sd);

	v4l2_async_unregister_subdev(sd);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&gc2355->ctrls.handler);

	pm_runtime_disable(&client->dev);
	if (!pm_runtime_status_suspended(&client->dev))
		gc2355_power_off(&client->dev);
	pm_runtime_set_suspended(&client->dev);
}

static const struct of_device_id gc2355_dt_ids[] = {
	{ .compatible = "galaxycore,gc2355" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, gc2355_dt_ids);

static const struct dev_pm_ops gc2355_pm_ops = {
	RUNTIME_PM_OPS(gc2355_power_off, gc2355_power_on, NULL)
};

static struct i2c_driver gc2355_i2c_driver = {
	.driver = {
		.name = "gc2355",
		.of_match_table = gc2355_dt_ids,
		.pm = pm_ptr(&gc2355_pm_ops),
	},
	.probe = gc2355_probe,
	.remove = gc2355_remove,
};

module_i2c_driver(gc2355_i2c_driver);

MODULE_DESCRIPTION("GalaxyCore GC2355 sensor driver");
MODULE_LICENSE("GPL");
