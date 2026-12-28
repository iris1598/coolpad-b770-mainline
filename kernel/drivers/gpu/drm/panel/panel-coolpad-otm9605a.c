// SPDX-License-Identifier: GPL-2.0-only
// Copyright (c) 2026 FIXME
// Generated with linux-mdss-dsi-panel-driver-generator from vendor device tree:
//   Copyright (c) 2013, The Linux Foundation. All rights reserved. (FIXME)

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/mod_devicetable.h>
#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/regulator/consumer.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>
#include <drm/drm_probe_helper.h>
#include <video/mipi_display.h>

struct otm9605a_lide_550 {
	struct drm_panel panel;
	struct mipi_dsi_device *dsi;
	struct regulator_bulk_data *supplies;
	struct gpio_desc *reset_gpio;
	struct gpio_desc *backlight_gpio;
	struct mutex bl_dsi_lock;
	spinlock_t bl_state_lock;
	struct work_struct bl_work;
	u16 pending_brightness;
	int last_brightness;
	bool pending_valid;
	bool prepared;
	bool bl_gpio_on;
};

static const struct regulator_bulk_data otm9605a_lide_550_supplies[] = {
	{ .supply = "vddio" },
	{ .supply = "vdd" },
	{ .supply = "vsp" },
	{ .supply = "vsn" },
};

static inline
struct otm9605a_lide_550 *to_otm9605a_lide_550(struct drm_panel *panel)
{
	return container_of_const(panel, struct otm9605a_lide_550, panel);
}

static void otm9605a_lide_550_reset(struct otm9605a_lide_550 *ctx)
{
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	msleep(20);
	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	usleep_range(10000, 11000);
	gpiod_set_value_cansleep(ctx->reset_gpio, 0);
	msleep(70);
}

static int otm9605a_lide_550_on(struct otm9605a_lide_550 *ctx)
{
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	ctx->dsi->mode_flags |= MIPI_DSI_MODE_LPM;

	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x96, 0x05, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0x96, 0x05);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc5);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xb0, 0x03);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x89);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc0, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb4);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc0, 0x50);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc1, 0x36, 0x66);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xa0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc1, 0x02);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc4, 0x9c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x87);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc4, 0x40);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x84);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc4, 0x18);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x91);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x76);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x93);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x03, 0x55, 0x55);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb1);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x28);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb2);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xf5, 0x15, 0x00, 0x15, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb2);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc5, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x90);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xa0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x04, 0x04, 0x04, 0x04, 0x00,
				     0x00, 0x04, 0x04, 0x04, 0x04, 0x00, 0x00,
				     0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xd0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x04,
				     0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xe0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xf0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcb,
				     0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
				     0xff, 0xff, 0xff);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x00, 0x00, 0x26, 0x25, 0x02, 0x06, 0x00,
				     0x00, 0x0a, 0x0e);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x90);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x0c, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x26, 0x25,
				     0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xa0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x05, 0x00, 0x00, 0x09, 0x0d, 0x0b, 0x0f,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x00, 0x00, 0x25, 0x26, 0x05, 0x01, 0x00,
				     0x00, 0x0f, 0x0b);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x0d, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x25, 0x26,
				     0x06);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xd0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcc,
				     0x02, 0x00, 0x00, 0x10, 0x0c, 0x0e, 0x0a,
				     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				     0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x87, 0x03, 0x28, 0x86, 0x03, 0x28, 0x00,
				     0x0f, 0x00, 0x00, 0x0f, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x90);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x33, 0xbe, 0x28, 0x33, 0xbf, 0x28, 0xf0,
				     0x00, 0x00, 0xf0, 0x00, 0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xa0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x38, 0x03, 0x83, 0xc0, 0x8a, 0x18, 0x00,
				     0x38, 0x02, 0x83, 0xc1, 0x89, 0x18, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x38, 0x01, 0x83, 0xc2, 0x88, 0x18, 0x00,
				     0x38, 0x00, 0x83, 0xc3, 0x87, 0x18, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x30, 0x00, 0x83, 0xc4, 0x86, 0x18, 0x00,
				     0x30, 0x01, 0x83, 0xc5, 0x85, 0x18, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xd0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xce,
				     0x30, 0x02, 0x83, 0xc6, 0x84, 0x18, 0x00,
				     0x30, 0x03, 0x83, 0xc7, 0x83, 0x18, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xc0);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xcf,
				     0x01, 0x01, 0x20, 0x20, 0x00, 0x00, 0x01,
				     0x00, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd8, 0x6f, 0x6f);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe1,
				     0x02, 0x09, 0x0e, 0x0d, 0x06, 0x0e, 0x0b,
				     0x0a, 0x04, 0x08, 0x0c, 0x07, 0x0e, 0x0d,
				     0x06, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xe2,
				     0x02, 0x08, 0x0d, 0x0d, 0x05, 0x0f, 0x0b,
				     0x09, 0x04, 0x08, 0x0c, 0x07, 0x0e, 0x0d,
				     0x06, 0x01);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xd6, 0x18);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x80);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xca,
				     0x80, 0xb9, 0xbe, 0xc3, 0xc8, 0xcd, 0xd2,
				     0xd7, 0xdc, 0xe1, 0xe6, 0xeb, 0xf0, 0xf5,
				     0xff, 0xff, 0xc3, 0xff, 0xc3, 0xff, 0xc3,
				     0xff, 0x05, 0x03, 0x05, 0x03, 0x05, 0x03);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x10);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0xa9, 0xaa, 0x99,
				     0x99, 0x99, 0x99, 0x99, 0x99, 0x89, 0x78,
				     0x67, 0x56, 0x45, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x11);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0xa9, 0xaa, 0x99,
				     0x99, 0x99, 0x99, 0x99, 0x99, 0x89, 0x78,
				     0x67, 0x56, 0x45, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x12);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x99, 0x9a, 0x99,
				     0x99, 0x99, 0x99, 0x99, 0x99, 0x88, 0x88,
				     0x77, 0x66, 0x45, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x13);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x99, 0x89, 0x99,
				     0x99, 0x99, 0x99, 0x99, 0x99, 0x88, 0x88,
				     0x78, 0x67, 0x45, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x14);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x99, 0x88, 0x99,
				     0x99, 0x99, 0x99, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x77, 0x45, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x15);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x99, 0x88, 0x98,
				     0x99, 0x89, 0x99, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x78, 0x46, 0x33);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x16);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x89, 0x88, 0x98,
				     0x99, 0x89, 0x98, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x78, 0x56, 0x34);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x17);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x89, 0x88, 0x88,
				     0x98, 0x99, 0x88, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x88, 0x57, 0x34);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x18);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x98, 0x99, 0x99, 0x88, 0x88, 0x88,
				     0x88, 0x77, 0x67, 0x45);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x19);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x89, 0x88, 0x88,
				     0x88, 0x88, 0x98, 0x99, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x67, 0x45);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x1a);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x99, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x88, 0x99, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x77, 0x55);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x1b);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x89, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x98, 0x88, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x77, 0x57);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x1c);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x99, 0x99, 0x88, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x98, 0x88, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x88, 0x56);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x1d);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc8,
				     0x80, 0x98, 0x99, 0x88, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88,
				     0x88, 0x88, 0x88, 0x67);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc7, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb1);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc6, 0x06);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0xb4);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xc6, 0x10);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xec,
				     0x40, 0x43, 0x34, 0x44, 0x43, 0x34, 0x44,
				     0x43, 0x34, 0x44, 0x43, 0x34, 0x44, 0x43,
				     0x34, 0x44, 0x34, 0x44, 0x43, 0x34, 0x44,
				     0x43, 0x34, 0x44, 0x43, 0x34, 0x44, 0x43,
				     0x34, 0x44, 0x43, 0x34, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xed,
				     0x40, 0x44, 0x44, 0x34, 0x44, 0x44, 0x44,
				     0x44, 0x44, 0x44, 0x43, 0x44, 0x44, 0x44,
				     0x44, 0x44, 0x34, 0x44, 0x44, 0x44, 0x44,
				     0x44, 0x34, 0x44, 0x44, 0x44, 0x44, 0x44,
				     0x44, 0x43, 0x44, 0x44, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xee,
				     0x40, 0x43, 0x34, 0x34, 0x44, 0x43, 0x34,
				     0x44, 0x43, 0x34, 0x34, 0x44, 0x43, 0x34,
				     0x44, 0x43, 0x34, 0x34, 0x44, 0x43, 0x34,
				     0x44, 0x43, 0x43, 0x34, 0x44, 0x43, 0x34,
				     0x44, 0x43, 0x43, 0x34, 0x04);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x00, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0xff, 0xff, 0xff, 0xff);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x51, 0x00);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x53, 0x24);
	mipi_dsi_dcs_write_seq_multi(&dsi_ctx, 0x55, 0x00);
	mipi_dsi_dcs_exit_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);
	mipi_dsi_dcs_set_display_on_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 20);

	return dsi_ctx.accum_err;
}

static int otm9605a_lide_550_off(struct otm9605a_lide_550 *ctx)
{
	struct mipi_dsi_multi_context dsi_ctx = { .dsi = ctx->dsi };

	ctx->dsi->mode_flags &= ~MIPI_DSI_MODE_LPM;

	mipi_dsi_dcs_set_display_off_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 50);
	mipi_dsi_dcs_enter_sleep_mode_multi(&dsi_ctx);
	mipi_dsi_msleep(&dsi_ctx, 120);

	return dsi_ctx.accum_err;
}

static int otm9605a_lide_550_prepare(struct drm_panel *panel)
{
	struct otm9605a_lide_550 *ctx = to_otm9605a_lide_550(panel);
	struct device *dev = &ctx->dsi->dev;
	unsigned long flags;
	int ret;

	mutex_lock(&ctx->bl_dsi_lock);

	ret = regulator_bulk_enable(ARRAY_SIZE(otm9605a_lide_550_supplies), ctx->supplies);
	if (ret < 0) {
		dev_err(dev, "Failed to enable regulators: %d\n", ret);
		mutex_unlock(&ctx->bl_dsi_lock);
		return ret;
	}

	otm9605a_lide_550_reset(ctx);

	ret = otm9605a_lide_550_on(ctx);
	if (ret < 0) {
		dev_err(dev, "Failed to initialize panel: %d\n", ret);
		gpiod_set_value_cansleep(ctx->reset_gpio, 1);
		regulator_bulk_disable(ARRAY_SIZE(otm9605a_lide_550_supplies), ctx->supplies);
		mutex_unlock(&ctx->bl_dsi_lock);
		return ret;
	}

	spin_lock_irqsave(&ctx->bl_state_lock, flags);
	ctx->prepared = true;
	ctx->pending_valid = false;
	spin_unlock_irqrestore(&ctx->bl_state_lock, flags);

	ctx->bl_gpio_on = false;
	ctx->last_brightness = -1;
	mutex_unlock(&ctx->bl_dsi_lock);

	return 0;
}

static int otm9605a_lide_550_unprepare(struct drm_panel *panel)
{
	struct otm9605a_lide_550 *ctx = to_otm9605a_lide_550(panel);
	struct device *dev = &ctx->dsi->dev;
	unsigned long flags;
	int ret;

	spin_lock_irqsave(&ctx->bl_state_lock, flags);
	ctx->prepared = false;
	ctx->pending_valid = false;
	spin_unlock_irqrestore(&ctx->bl_state_lock, flags);

	cancel_work_sync(&ctx->bl_work);

	mutex_lock(&ctx->bl_dsi_lock);
	if (ctx->bl_gpio_on) {
		gpiod_set_value_cansleep(ctx->backlight_gpio, 0);
		ctx->bl_gpio_on = false;
	}
	ctx->last_brightness = -1;

	ret = otm9605a_lide_550_off(ctx);
	if (ret < 0)
		dev_err(dev, "Failed to un-initialize panel: %d\n", ret);

	gpiod_set_value_cansleep(ctx->reset_gpio, 1);
	regulator_bulk_disable(ARRAY_SIZE(otm9605a_lide_550_supplies), ctx->supplies);
	mutex_unlock(&ctx->bl_dsi_lock);

	return 0;
}

static const struct drm_display_mode otm9605a_lide_550_mode = {
	.clock = (540 + 52 + 4 + 48) * (960 + 18 + 2 + 14) * 60 / 1000,
	.hdisplay = 540,
	.hsync_start = 540 + 52,
	.hsync_end = 540 + 52 + 4,
	.htotal = 540 + 52 + 4 + 48,
	.vdisplay = 960,
	.vsync_start = 960 + 18,
	.vsync_end = 960 + 18 + 2,
	.vtotal = 960 + 18 + 2 + 14,
	.width_mm = 68,
	.height_mm = 120,
	.type = DRM_MODE_TYPE_DRIVER,
};

static int otm9605a_lide_550_get_modes(struct drm_panel *panel,
				       struct drm_connector *connector)
{
	return drm_connector_helper_get_modes_fixed(connector, &otm9605a_lide_550_mode);
}

static const struct drm_panel_funcs otm9605a_lide_550_panel_funcs = {
	.prepare = otm9605a_lide_550_prepare,
	.unprepare = otm9605a_lide_550_unprepare,
	.get_modes = otm9605a_lide_550_get_modes,
};

static int otm9605a_lide_550_set_bl_dcs(struct otm9605a_lide_550 *ctx, u8 level)
{
	struct mipi_dsi_device *dsi = ctx->dsi;
	ssize_t ret;

	/*
	 * OTM9605A expects an 8-bit 1-param DCS 0x51 write; sending it in LP mode
	 * during BLLP avoids HS clock-lane transitions in non-continuous video mode.
	 */
	dsi->mode_flags |= MIPI_DSI_MODE_LPM;
	ret = mipi_dsi_dcs_write(dsi, MIPI_DCS_SET_DISPLAY_BRIGHTNESS,
				 &level, sizeof(level));
	return ret < 0 ? (int)ret : 0;
}

static void otm9605a_lide_550_bl_work(struct work_struct *work)
{
	struct otm9605a_lide_550 *ctx =
		container_of(work, struct otm9605a_lide_550, bl_work);
	struct mipi_dsi_device *dsi = ctx->dsi;
	unsigned long flags;
	u16 brightness;
	bool valid;
	int ret;

	for (;;) {
		spin_lock_irqsave(&ctx->bl_state_lock, flags);
		valid = ctx->pending_valid && ctx->prepared;
		brightness = ctx->pending_brightness;
		ctx->pending_valid = false;
		spin_unlock_irqrestore(&ctx->bl_state_lock, flags);

		if (!valid)
			break;

		mutex_lock(&ctx->bl_dsi_lock);
		if (ctx->prepared && (ctx->last_brightness != brightness || !ctx->bl_gpio_on)) {
			ret = otm9605a_lide_550_set_bl_dcs(ctx, brightness);
			if (ret < 0) {
				dev_dbg(&dsi->dev, "Failed to update brightness: %d\n", ret);
			} else {
				ctx->last_brightness = brightness;
				if (!ctx->bl_gpio_on) {
					gpiod_set_value_cansleep(ctx->backlight_gpio, 1);
					ctx->bl_gpio_on = true;
				}
			}
		}
		mutex_unlock(&ctx->bl_dsi_lock);
	}
}

static int otm9605a_lide_550_bl_update_status(struct backlight_device *bl)
{
	struct mipi_dsi_device *dsi = bl_get_data(bl);
	struct otm9605a_lide_550 *ctx = mipi_dsi_get_drvdata(dsi);
	u16 brightness = backlight_get_brightness(bl);
	unsigned long flags;
	bool prepared;
	int ret = 0;

	spin_lock_irqsave(&ctx->bl_state_lock, flags);
	prepared = ctx->prepared;
	if (!prepared) {
		ctx->pending_valid = false;
	} else if (brightness == 0) {
		ctx->pending_valid = false;
	} else {
		ctx->pending_brightness = brightness;
		ctx->pending_valid = true;
		schedule_work(&ctx->bl_work);
	}
	spin_unlock_irqrestore(&ctx->bl_state_lock, flags);

	if (!prepared || brightness > 0)
		return 0;

	cancel_work_sync(&ctx->bl_work);

	mutex_lock(&ctx->bl_dsi_lock);
	if (ctx->prepared) {
		if (ctx->bl_gpio_on) {
			gpiod_set_value_cansleep(ctx->backlight_gpio, 0);
			ctx->bl_gpio_on = false;
		}
		if (ctx->last_brightness != 0) {
			ret = otm9605a_lide_550_set_bl_dcs(ctx, 0);
			if (ret == 0)
				ctx->last_brightness = 0;
		}
	}
	mutex_unlock(&ctx->bl_dsi_lock);

	return ret < 0 ? ret : 0;
}

static const struct backlight_ops otm9605a_lide_550_bl_ops = {
	.update_status = otm9605a_lide_550_bl_update_status,
};

static struct backlight_device *
otm9605a_lide_550_create_backlight(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	const struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.brightness = 255,
		.max_brightness = 255,
	};

	return devm_backlight_device_register(dev, dev_name(dev), dev, dsi,
					      &otm9605a_lide_550_bl_ops, &props);
}

static int otm9605a_lide_550_probe(struct mipi_dsi_device *dsi)
{
	struct device *dev = &dsi->dev;
	struct otm9605a_lide_550 *ctx;
	int ret;

	ctx = devm_drm_panel_alloc(dev, struct otm9605a_lide_550, panel,
				   &otm9605a_lide_550_panel_funcs,
				   DRM_MODE_CONNECTOR_DSI);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	ret = devm_regulator_bulk_get_const(dev,
					    ARRAY_SIZE(otm9605a_lide_550_supplies),
					    otm9605a_lide_550_supplies,
					    &ctx->supplies);
	if (ret < 0)
		return ret;

	ctx->reset_gpio = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(ctx->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->reset_gpio),
				     "Failed to get reset-gpios\n");

	ctx->backlight_gpio = devm_gpiod_get(dev, "backlight", GPIOD_OUT_LOW);
	if (IS_ERR(ctx->backlight_gpio))
		return dev_err_probe(dev, PTR_ERR(ctx->backlight_gpio),
				     "Failed to get backlight-gpios\n");

	ctx->dsi = dsi;
	mutex_init(&ctx->bl_dsi_lock);
	spin_lock_init(&ctx->bl_state_lock);
	INIT_WORK(&ctx->bl_work, otm9605a_lide_550_bl_work);
	ctx->last_brightness = -1;
	mipi_dsi_set_drvdata(dsi, ctx);

	dsi->lanes = 2;
	dsi->format = MIPI_DSI_FMT_RGB888;
	dsi->mode_flags = MIPI_DSI_MODE_VIDEO | MIPI_DSI_MODE_VIDEO_BURST |
			  MIPI_DSI_MODE_VIDEO_HSE | MIPI_DSI_MODE_NO_EOT_PACKET |
			  MIPI_DSI_CLOCK_NON_CONTINUOUS | MIPI_DSI_MODE_LPM;

	ctx->panel.prepare_prev_first = true;

	ctx->panel.backlight = otm9605a_lide_550_create_backlight(dsi);
	if (IS_ERR(ctx->panel.backlight))
		return dev_err_probe(dev, PTR_ERR(ctx->panel.backlight),
				     "Failed to create backlight\n");

	drm_panel_add(&ctx->panel);

	ret = mipi_dsi_attach(dsi);
	if (ret < 0) {
		drm_panel_remove(&ctx->panel);
		return dev_err_probe(dev, ret, "Failed to attach to DSI host\n");
	}

	return 0;
}

static void otm9605a_lide_550_remove(struct mipi_dsi_device *dsi)
{
	struct otm9605a_lide_550 *ctx = mipi_dsi_get_drvdata(dsi);
	int ret;

	ret = mipi_dsi_detach(dsi);
	if (ret < 0)
		dev_err(&dsi->dev, "Failed to detach from DSI host: %d\n", ret);

	drm_panel_remove(&ctx->panel);

	spin_lock_irq(&ctx->bl_state_lock);
	ctx->prepared = false;
	ctx->pending_valid = false;
	spin_unlock_irq(&ctx->bl_state_lock);
	cancel_work_sync(&ctx->bl_work);
	mutex_destroy(&ctx->bl_dsi_lock);
}

static const struct of_device_id otm9605a_lide_550_of_match[] = {
	{ .compatible = "coolpad,b770-otm9605a" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, otm9605a_lide_550_of_match);

static struct mipi_dsi_driver otm9605a_lide_550_driver = {
	.probe = otm9605a_lide_550_probe,
	.remove = otm9605a_lide_550_remove,
	.driver = {
		.name = "panel-coolpad-otm9605a",
		.of_match_table = otm9605a_lide_550_of_match,
	},
};
module_mipi_dsi_driver(otm9605a_lide_550_driver);

MODULE_AUTHOR("linux-mdss-dsi-panel-driver-generator <fix@me>"); // FIXME
MODULE_DESCRIPTION("DRM driver for LCD_TYPE_OTM9605A_LIDE_QHD_550");
MODULE_LICENSE("GPL");
