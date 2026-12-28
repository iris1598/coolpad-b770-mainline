// SPDX-License-Identifier: GPL-2.0-only
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/i2c.h>
#include <linux/clk.h>
#include <linux/regulator/consumer.h>
#include <linux/gpio/consumer.h>
#include <linux/delay.h>

struct cam_probe_data {
	struct i2c_adapter *adap;
	struct regulator *vio;
	struct regulator *vaf;
	struct clk *mclk0;
	struct clk *mclk1;
	struct gpio_desc *vana;
	struct gpio_desc *vdig;
	struct gpio_desc *rear_stby;
	struct gpio_desc *rear_rst;
	struct gpio_desc *front_stby;
	struct gpio_desc *front_rst;
};

static int cci_read_bare(struct i2c_adapter *adap, u16 addr, u8 *val)
{
	struct i2c_msg msg = {
		.addr = addr,
		.flags = I2C_M_RD,
		.len = 1,
		.buf = val,
	};
	return i2c_transfer(adap, &msg, 1);
}

static int cci_read_reg8(struct i2c_adapter *adap, u16 addr, u8 reg, u8 *buf, int len)
{
	struct i2c_msg msgs[2] = {
		{ .addr = addr, .flags = 0, .len = 1, .buf = &reg },
		{ .addr = addr, .flags = I2C_M_RD, .len = len, .buf = buf },
	};
	return i2c_transfer(adap, msgs, 2);
}

static int cci_read_reg16(struct i2c_adapter *adap, u16 addr, u16 reg, u8 *buf, int len)
{
	u8 rbuf[2] = { reg >> 8, reg & 0xff };
	struct i2c_msg msgs[2] = {
		{ .addr = addr, .flags = 0, .len = 2, .buf = rbuf },
		{ .addr = addr, .flags = I2C_M_RD, .len = len, .buf = buf },
	};
	return i2c_transfer(adap, msgs, 2);
}

static void run_scan_phase(struct device *dev, struct cam_probe_data *d,
			   const char *name, int rs, int rr, int fs, int fr)
{
	u8 buf[4];
	u16 addr;
	int ret;
	const u16 cam_addrs[] = { 0x10, 0x1a, 0x20, 0x2d, 0x30, 0x34, 0x36, 0x3b, 0x3c, 0x3d };
	int i;

	gpiod_set_value_cansleep(d->rear_stby, rs);
	gpiod_set_value_cansleep(d->rear_rst, rr);
	gpiod_set_value_cansleep(d->front_stby, fs);
	gpiod_set_value_cansleep(d->front_rst, fr);
	msleep(20);

	dev_info(dev, "=== PHASE %s (rear_stby=%d rear_rst=%d front_stby=%d front_rst=%d) ===\n",
		 name, rs, rr, fs, fr);

	for (addr = 0x08; addr <= 0x77; addr++) {
		u8 b = 0;
		ret = cci_read_bare(d->adap, addr, &b);
		if (ret == 1)
			dev_info(dev, "  BARE ACK @ 0x%02x -> 0x%02x\n", addr, b);
	}

	for (i = 0; i < ARRAY_SIZE(cam_addrs); i++) {
		addr = cam_addrs[i];
		memset(buf, 0, sizeof(buf));
		if (cci_read_reg16(d->adap, addr, 0x0000, buf, 2) == 2)
			dev_info(dev, "  R16[0x0000] @ 0x%02x -> %02x %02x\n", addr, buf[0], buf[1]);
		memset(buf, 0, sizeof(buf));
		if (cci_read_reg16(d->adap, addr, 0x300a, buf, 3) == 2)
			dev_info(dev, "  R16[0x300a] @ 0x%02x -> %02x %02x %02x\n", addr, buf[0], buf[1], buf[2]);
		memset(buf, 0, sizeof(buf));
		if (cci_read_reg8(d->adap, addr, 0xf0, buf, 2) == 2)
			dev_info(dev, "  R8[0xf0]    @ 0x%02x -> %02x %02x\n", addr, buf[0], buf[1]);
		memset(buf, 0, sizeof(buf));
		if (cci_read_reg16(d->adap, addr, 0x00f0, buf, 2) == 2)
			dev_info(dev, "  R16[0x00f0] @ 0x%02x -> %02x %02x\n", addr, buf[0], buf[1]);
	}
}

static int b770_cam_probe_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device_node *bus_np;
	struct cam_probe_data *d;
	int ret;

	d = devm_kzalloc(dev, sizeof(*d), GFP_KERNEL);
	if (!d)
		return -ENOMEM;

	bus_np = of_parse_phandle(dev->of_node, "i2c-bus", 0);
	if (!bus_np)
		return -EINVAL;
	d->adap = of_find_i2c_adapter_by_node(bus_np);
	of_node_put(bus_np);
	if (!d->adap)
		return -EPROBE_DEFER;

	d->vio = devm_regulator_get(dev, "vio");
	if (IS_ERR(d->vio)) {
		ret = PTR_ERR(d->vio);
		goto err_put_adap;
	}
	d->vaf = devm_regulator_get(dev, "vaf");
	if (IS_ERR(d->vaf)) {
		ret = PTR_ERR(d->vaf);
		goto err_put_adap;
	}

	d->mclk0 = devm_clk_get(dev, "mclk0");
	if (IS_ERR(d->mclk0)) {
		ret = PTR_ERR(d->mclk0);
		goto err_put_adap;
	}
	d->mclk1 = devm_clk_get(dev, "mclk1");
	if (IS_ERR(d->mclk1)) {
		ret = PTR_ERR(d->mclk1);
		goto err_put_adap;
	}

	d->vana = devm_gpiod_get(dev, "vana", GPIOD_OUT_LOW);
	if (IS_ERR(d->vana)) { ret = PTR_ERR(d->vana); goto err_put_adap; }
	d->vdig = devm_gpiod_get(dev, "vdig", GPIOD_OUT_LOW);
	if (IS_ERR(d->vdig)) { ret = PTR_ERR(d->vdig); goto err_put_adap; }
	d->rear_stby = devm_gpiod_get(dev, "rear-stby", GPIOD_OUT_LOW);
	if (IS_ERR(d->rear_stby)) { ret = PTR_ERR(d->rear_stby); goto err_put_adap; }
	d->rear_rst = devm_gpiod_get(dev, "rear-rst", GPIOD_OUT_LOW);
	if (IS_ERR(d->rear_rst)) { ret = PTR_ERR(d->rear_rst); goto err_put_adap; }
	d->front_stby = devm_gpiod_get(dev, "front-stby", GPIOD_OUT_LOW);
	if (IS_ERR(d->front_stby)) { ret = PTR_ERR(d->front_stby); goto err_put_adap; }
	d->front_rst = devm_gpiod_get(dev, "front-rst", GPIOD_OUT_LOW);
	if (IS_ERR(d->front_rst)) { ret = PTR_ERR(d->front_rst); goto err_put_adap; }

	platform_set_drvdata(pdev, d);

	ret = regulator_enable(d->vio);
	if (ret) goto err_put_adap;
	regulator_set_voltage(d->vaf, 2800000, 2800000);
	ret = regulator_enable(d->vaf);
	if (ret) goto err_dis_vio;

	gpiod_set_value_cansleep(d->vana, 1);
	msleep(2);
	gpiod_set_value_cansleep(d->vdig, 1);
	msleep(5);

	clk_set_rate(d->mclk0, 23880000);
	clk_set_rate(d->mclk1, 23880000);
	ret = clk_prepare_enable(d->mclk0);
	if (ret) goto err_dis_vaf;
	ret = clk_prepare_enable(d->mclk1);
	if (ret) goto err_dis_mclk0;

	dev_info(dev, "clks enabled: mclk0=%lu mclk1=%lu, adap=%s\n",
		 clk_get_rate(d->mclk0), clk_get_rate(d->mclk1), d->adap->name);
	msleep(10);

	run_scan_phase(dev, d, "P1_ALL_HIGH", 1, 1, 1, 1);
	run_scan_phase(dev, d, "P2_GC_LOW",   1, 0, 0, 1);
	run_scan_phase(dev, d, "P3_ALT_LOW",  0, 1, 0, 0);
	run_scan_phase(dev, d, "P4_REAR_INV", 0, 0, 1, 0);

	return 0;

err_dis_mclk0:
	clk_disable_unprepare(d->mclk0);
err_dis_vaf:
	gpiod_set_value_cansleep(d->vdig, 0);
	gpiod_set_value_cansleep(d->vana, 0);
	regulator_disable(d->vaf);
err_dis_vio:
	regulator_disable(d->vio);
err_put_adap:
	i2c_put_adapter(d->adap);
	return ret;
}

static void b770_cam_probe_remove(struct platform_device *pdev)
{
	struct cam_probe_data *d = platform_get_drvdata(pdev);

	gpiod_set_value_cansleep(d->rear_stby, 0);
	gpiod_set_value_cansleep(d->rear_rst, 0);
	gpiod_set_value_cansleep(d->front_stby, 0);
	gpiod_set_value_cansleep(d->front_rst, 0);
	clk_disable_unprepare(d->mclk1);
	clk_disable_unprepare(d->mclk0);
	gpiod_set_value_cansleep(d->vdig, 0);
	gpiod_set_value_cansleep(d->vana, 0);
	regulator_disable(d->vaf);
	regulator_disable(d->vio);
	i2c_put_adapter(d->adap);
}

static const struct of_device_id b770_cam_probe_of[] = {
	{ .compatible = "coolpad,b770-cam-probe" },
	{}
};
MODULE_DEVICE_TABLE(of, b770_cam_probe_of);

static struct platform_driver b770_cam_probe_driver = {
	.probe = b770_cam_probe_probe,
	.remove = b770_cam_probe_remove,
	.driver = {
		.name = "b770-cam-probe",
		.of_match_table = b770_cam_probe_of,
	},
};
module_platform_driver(b770_cam_probe_driver);
MODULE_LICENSE("GPL");
