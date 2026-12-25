// SPDX-License-Identifier: GPL-2.0
/*
 * NXP PN544/PN560/SN1xx NFC I2C Driver for Linux 6.12
 * Target: Infinix Note 30 Pro (X678B / MT6789)
 *
 * Matches dtbo_a fragment@23 nfc_nxp@28 on i2c3:
 *   compatible = "nxp,pn544"
 *   reg = <0x28>
 *   nxp,pn544-irq = <&pio 1 0>
 *   nxp,pn544-ven = <&pio 44 0>
 *   nxp,pn544-fw-dwnld = <&pio 10 0>
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/ioctl.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/poll.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#define NFC_I2C_DRV_NAME	"pn544"
#define NFC_DEV_NAME		"pn553"
#define MAX_BUFFER_SIZE		512

#define PN544_MAGIC		0xE9
#define PN544_SET_PWR		_IOW(PN544_MAGIC, 0x01, unsigned int)
#define PN544_GET_IRQ		_IOR(PN544_MAGIC, 0x03, unsigned int)

struct nfc_dev {
	struct i2c_client *client;
	struct device *dev;
	struct miscdevice miscdev;
	wait_queue_head_t read_wq;
	struct mutex read_mutex;
	struct mutex write_mutex;
	spinlock_t irq_enabled_lock;
	int irq_gpio;
	int ven_gpio;
	int firm_gpio;
	int irq;
	bool irq_enabled;
	bool irq_wake_up;
	u8 read_kbuf[MAX_BUFFER_SIZE];
	u8 write_kbuf[MAX_BUFFER_SIZE];
};

static void nfc_disable_irq(struct nfc_dev *nfc)
{
	unsigned long flags;

	spin_lock_irqsave(&nfc->irq_enabled_lock, flags);
	if (nfc->irq_enabled) {
		disable_irq_nosync(nfc->irq);
		nfc->irq_enabled = false;
	}
	spin_unlock_irqrestore(&nfc->irq_enabled_lock, flags);
}

static void nfc_enable_irq(struct nfc_dev *nfc)
{
	unsigned long flags;

	spin_lock_irqsave(&nfc->irq_enabled_lock, flags);
	if (!nfc->irq_enabled) {
		enable_irq(nfc->irq);
		nfc->irq_enabled = true;
	}
	spin_unlock_irqrestore(&nfc->irq_enabled_lock, flags);
}

static irqreturn_t nfc_irq_handler(int irq, void *dev_id)
{
	struct nfc_dev *nfc = dev_id;

	nfc_disable_irq(nfc);
	wake_up(&nfc->read_wq);
	return IRQ_HANDLED;
}

static int nfc_get_irq_val(struct nfc_dev *nfc)
{
	struct gpio_desc *desc = gpio_to_desc(nfc->irq_gpio);

	return desc ? gpiod_get_raw_value(desc) : 0;
}

static void nfc_set_gpio(int gpio, int val)
{
	struct gpio_desc *desc;

	if (!gpio_is_valid(gpio))
		return;
	desc = gpio_to_desc(gpio);
	if (desc)
		gpiod_set_raw_value(desc, val);
}

static ssize_t nfc_dev_read(struct file *filp, char __user *buf,
			    size_t count, loff_t *offset)
{
	struct nfc_dev *nfc = container_of(filp->private_data,
					   struct nfc_dev, miscdev);
	int ret;

	if (count > MAX_BUFFER_SIZE)
		count = MAX_BUFFER_SIZE;

	mutex_lock(&nfc->read_mutex);

	if (!nfc_get_irq_val(nfc)) {
		if (filp->f_flags & O_NONBLOCK) {
			ret = -EAGAIN;
			goto out;
		}
		while (!nfc_get_irq_val(nfc)) {
			nfc_enable_irq(nfc);
			ret = wait_event_interruptible(nfc->read_wq,
						       nfc_get_irq_val(nfc));
			nfc_disable_irq(nfc);
			if (ret)
				goto out;
		}
	}

	ret = i2c_master_recv(nfc->client, nfc->read_kbuf, count);
	if (ret < 0) {
		dev_err(nfc->dev, "i2c_master_recv failed: %d\n", ret);
		goto out;
	}
	if (ret > (int)count) {
		ret = -EIO;
		goto out;
	}

	if (copy_to_user(buf, nfc->read_kbuf, ret)) {
		ret = -EFAULT;
		goto out;
	}

out:
	mutex_unlock(&nfc->read_mutex);
	return ret;
}

static ssize_t nfc_dev_write(struct file *filp, const char __user *buf,
			     size_t count, loff_t *offset)
{
	struct nfc_dev *nfc = container_of(filp->private_data,
					   struct nfc_dev, miscdev);
	int ret;

	if (count > MAX_BUFFER_SIZE)
		count = MAX_BUFFER_SIZE;

	mutex_lock(&nfc->write_mutex);
	if (copy_from_user(nfc->write_kbuf, buf, count)) {
		ret = -EFAULT;
		goto out;
	}

	ret = i2c_master_send(nfc->client, nfc->write_kbuf, count);
	if (ret != (int)count) {
		dev_err(nfc->dev, "i2c_master_send failed: %d\n", ret);
		if (ret >= 0)
			ret = -EIO;
	}

out:
	mutex_unlock(&nfc->write_mutex);
	return ret;
}

static __poll_t nfc_dev_poll(struct file *filp, poll_table *wait)
{
	struct nfc_dev *nfc = container_of(filp->private_data,
					   struct nfc_dev, miscdev);
	__poll_t mask = 0;

	poll_wait(filp, &nfc->read_wq, wait);
	if (nfc_get_irq_val(nfc)) {
		mask |= EPOLLIN | EPOLLRDNORM;
	} else {
		nfc_enable_irq(nfc);
	}
	return mask;
}

static long nfc_dev_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct nfc_dev *nfc = container_of(filp->private_data,
					   struct nfc_dev, miscdev);

	switch (cmd) {
	case PN544_SET_PWR:
		if (arg == 2) {
			/* Power on with firmware download mode */
			nfc_set_gpio(nfc->ven_gpio, 1);
			nfc_set_gpio(nfc->firm_gpio, 1);
			msleep(10);
			nfc_set_gpio(nfc->ven_gpio, 0);
			msleep(50);
			nfc_set_gpio(nfc->ven_gpio, 1);
			msleep(10);
			dev_info(nfc->dev, "PN544 fw download mode\n");
		} else if (arg == 1) {
			/* Power on normal */
			nfc_set_gpio(nfc->firm_gpio, 0);
			nfc_set_gpio(nfc->ven_gpio, 1);
			msleep(10);
			dev_info(nfc->dev, "PN544 power on\n");
		} else if (arg == 0) {
			/* Power off */
			nfc_set_gpio(nfc->firm_gpio, 0);
			nfc_set_gpio(nfc->ven_gpio, 0);
			msleep(10);
			dev_info(nfc->dev, "PN544 power off\n");
		} else {
			return -EINVAL;
		}
		return 0;
	case PN544_GET_IRQ:
		return nfc_get_irq_val(nfc);
	default:
		return -ENOTTY;
	}
}

static int nfc_dev_open(struct inode *inode, struct file *filp)
{
	return nonseekable_open(inode, filp);
}

static const struct file_operations nfc_dev_fops = {
	.owner = THIS_MODULE,
	.open = nfc_dev_open,
	.read = nfc_dev_read,
	.write = nfc_dev_write,
	.poll = nfc_dev_poll,
	.unlocked_ioctl = nfc_dev_ioctl,
	.compat_ioctl = compat_ptr_ioctl,
};

static int nfc_parse_dt(struct nfc_dev *nfc)
{
	struct device_node *np = nfc->dev->of_node;

	if (!np)
		return -EINVAL;

	nfc->irq_gpio = of_get_named_gpio(np, "nxp,pn544-irq", 0);
	nfc->ven_gpio = of_get_named_gpio(np, "nxp,pn544-ven", 0);
	nfc->firm_gpio = of_get_named_gpio(np, "nxp,pn544-fw-dwnld", 0);

	dev_info(nfc->dev, "DT GPIOs: irq=%d ven=%d firm=%d\n",
		 nfc->irq_gpio, nfc->ven_gpio, nfc->firm_gpio);

	if (!gpio_is_valid(nfc->irq_gpio) || !gpio_is_valid(nfc->ven_gpio))
		return -EINVAL;
	return 0;
}

static int nfc_i2c_probe(struct i2c_client *client)
{
	struct nfc_dev *nfc;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	nfc = devm_kzalloc(&client->dev, sizeof(*nfc), GFP_KERNEL);
	if (!nfc)
		return -ENOMEM;

	nfc->client = client;
	nfc->dev = &client->dev;
	init_waitqueue_head(&nfc->read_wq);
	mutex_init(&nfc->read_mutex);
	mutex_init(&nfc->write_mutex);
	spin_lock_init(&nfc->irq_enabled_lock);
	i2c_set_clientdata(client, nfc);

	ret = nfc_parse_dt(nfc);
	if (ret)
		return dev_err_probe(nfc->dev, ret, "failed to parse NFC DT\n");

	ret = devm_gpio_request_one(nfc->dev, nfc->irq_gpio, GPIOF_IN, "nfc_irq");
	if (ret)
		return dev_err_probe(nfc->dev, ret, "request irq gpio failed\n");

	ret = devm_gpio_request_one(nfc->dev, nfc->ven_gpio,
				    GPIOF_OUT_INIT_LOW, "nfc_ven");
	if (ret)
		return dev_err_probe(nfc->dev, ret, "request ven gpio failed\n");

	if (gpio_is_valid(nfc->firm_gpio)) {
		ret = devm_gpio_request_one(nfc->dev, nfc->firm_gpio,
					    GPIOF_OUT_INIT_LOW, "nfc_firm");
		if (ret)
			dev_warn(nfc->dev, "request firm gpio failed: %d\n", ret);
	}

	nfc->irq = gpiod_to_irq(gpio_to_desc(nfc->irq_gpio));
	if (nfc->irq <= 0)
		nfc->irq = client->irq;
	if (nfc->irq <= 0)
		return dev_err_probe(nfc->dev, -EINVAL, "invalid NFC irq\n");

	nfc->irq_enabled = true;
	ret = devm_request_irq(nfc->dev, nfc->irq, nfc_irq_handler,
			       IRQF_TRIGGER_HIGH, NFC_I2C_DRV_NAME, nfc);
	if (ret)
		return dev_err_probe(nfc->dev, ret, "request_irq(%d) failed\n", nfc->irq);
	nfc_disable_irq(nfc);

	nfc->miscdev.minor = MISC_DYNAMIC_MINOR;
	nfc->miscdev.name = NFC_DEV_NAME;
	nfc->miscdev.fops = &nfc_dev_fops;
	ret = misc_register(&nfc->miscdev);
	if (ret)
		return dev_err_probe(nfc->dev, ret, "misc_register failed\n");

	device_init_wakeup(nfc->dev, true);
	dev_info(nfc->dev, "probing nfc i2c successfully (/dev/%s, irq=%d)\n",
		 NFC_DEV_NAME, nfc->irq);
	return 0;
}

static void nfc_i2c_remove(struct i2c_client *client)
{
	struct nfc_dev *nfc = i2c_get_clientdata(client);

	if (!nfc)
		return;
	device_init_wakeup(nfc->dev, false);
	nfc_disable_irq(nfc);
	misc_deregister(&nfc->miscdev);
	nfc_set_gpio(nfc->ven_gpio, 0);
	nfc_set_gpio(nfc->firm_gpio, 0);
}

static const struct i2c_device_id nfc_i2c_id[] = {
	{ NFC_I2C_DRV_NAME, 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, nfc_i2c_id);

static const struct of_device_id nfc_i2c_of_match[] = {
	{ .compatible = "nxp,pn544" },
	{ }
};
MODULE_DEVICE_TABLE(of, nfc_i2c_of_match);

static struct i2c_driver nfc_i2c_driver = {
	.probe = nfc_i2c_probe,
	.remove = nfc_i2c_remove,
	.id_table = nfc_i2c_id,
	.driver = {
		.name = NFC_I2C_DRV_NAME,
		.of_match_table = nfc_i2c_of_match,
	},
};

module_i2c_driver(nfc_i2c_driver);

MODULE_DESCRIPTION("NXP PN544/SN1xx NFC I2C driver (X678B 6.12)");
MODULE_LICENSE("GPL");
