// SPDX-License-Identifier: GPL-2.0
/*
 * workloads/arm64-fs/driver/ub_urma.c — Out-of-tree Linux platform_driver for
 * aura-sim UB Remote Memory (0x60000000) & URMA MMIO Controller (0x0A000000).
 * Binds to DT node "huawei,ub-urma", handles GICv3 SPI 48 completion IRQ,
 * and exposes /dev/ub_urma for userspace ioctl access.
 */
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/completion.h>
#include <linux/atomic.h>
#include "ub_urma_uapi.h"

#define URMA_REG_MAGIC       0x00
#define URMA_REG_VERSION     0x04
#define URMA_REG_SRC_PA_LO   0x08
#define URMA_REG_SRC_PA_HI   0x0C
#define URMA_REG_DST_PA_LO   0x10
#define URMA_REG_DST_PA_HI   0x14
#define URMA_REG_LEN         0x18
#define URMA_REG_OP          0x1C
#define URMA_REG_DOORBELL    0x20
#define URMA_REG_CQ_COUNT    0x24
#define URMA_REG_CQ_STATUS   0x28
#define URMA_REG_IRQ_STATUS  0x2C
#define URMA_REG_REMOTE_TXNS 0x30
#define URMA_REG_GIC_IRQS    0x34

#define URMA_MAGIC_EXPECTED  0x5542524Du

struct ub_urma_dev {
	void __iomem *mmio;
	void __iomem *remote;
	resource_size_t mmio_pa;
	u64 remote_pa;
	u64 remote_sz;
	int irq;
	atomic_t irq_count;
	struct completion done;
	struct miscdevice misc;
};

static struct ub_urma_dev *g_udev;

static irqreturn_t ub_urma_isr(int irq, void *data)
{
	struct ub_urma_dev *udev = data;
	u32 st = readl(udev->mmio + URMA_REG_IRQ_STATUS);

	if (!(st & 1u))
		return IRQ_NONE;

	/* Ack RW1C IRQ status bit and wake waiter */
	writel(1u, udev->mmio + URMA_REG_IRQ_STATUS);
	atomic_inc(&udev->irq_count);
	complete(&udev->done);
	return IRQ_HANDLED;
}

static long ub_urma_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct ub_urma_dev *udev = g_udev;

	if (!udev)
		return -ENODEV;

	switch (cmd) {
	case UB_URMA_IOC_REM_WRITE32: {
		struct ub_rem_rw rw;
		if (copy_from_user(&rw, (void __user *)arg, sizeof(rw)))
			return -EFAULT;
		if (rw.offset + 4 > udev->remote_sz || (rw.offset & 3))
			return -EINVAL;
		writel(rw.value, udev->remote + rw.offset);
		return 0;
	}
	case UB_URMA_IOC_REM_READ32: {
		struct ub_rem_rw rw;
		if (copy_from_user(&rw, (void __user *)arg, sizeof(rw)))
			return -EFAULT;
		if (rw.offset + 4 > udev->remote_sz || (rw.offset & 3))
			return -EINVAL;
		rw.value = readl(udev->remote + rw.offset);
		if (copy_to_user((void __user *)arg, &rw, sizeof(rw)))
			return -EFAULT;
		return 0;
	}
	case UB_URMA_IOC_SUBMIT: {
		struct ub_urma_req req;
		unsigned long rem;
		if (copy_from_user(&req, (void __user *)arg, sizeof(req)))
			return -EFAULT;
		reinit_completion(&udev->done);
		writel((u32)(req.src_pa & 0xffffffffu), udev->mmio + URMA_REG_SRC_PA_LO);
		writel((u32)(req.src_pa >> 32),         udev->mmio + URMA_REG_SRC_PA_HI);
		writel((u32)(req.dst_pa & 0xffffffffu), udev->mmio + URMA_REG_DST_PA_LO);
		writel((u32)(req.dst_pa >> 32),         udev->mmio + URMA_REG_DST_PA_HI);
		writel(req.len, udev->mmio + URMA_REG_LEN);
		writel(req.op,  udev->mmio + URMA_REG_OP);
		writel(1u,      udev->mmio + URMA_REG_DOORBELL);

		rem = wait_for_completion_timeout(&udev->done, HZ);
		if (rem == 0)
			return -ETIMEDOUT;

		req.cq_count    = readl(udev->mmio + URMA_REG_CQ_COUNT);
		req.irq_count   = (u32)atomic_read(&udev->irq_count);
		req.remote_txns = readl(udev->mmio + URMA_REG_REMOTE_TXNS);
		if (copy_to_user((void __user *)arg, &req, sizeof(req)))
			return -EFAULT;
		return 0;
	}
	default:
		return -ENOTTY;
	}
}

static const struct file_operations ub_urma_fops = {
	.owner          = THIS_MODULE,
	.unlocked_ioctl = ub_urma_ioctl,
};

static int ub_urma_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct resource *res;
	struct ub_urma_dev *udev;
	u32 magic;
	int ret;

	udev = devm_kzalloc(dev, sizeof(*udev), GFP_KERNEL);
	if (!udev)
		return -ENOMEM;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	udev->mmio = devm_ioremap_resource(dev, res);
	if (IS_ERR(udev->mmio))
		return PTR_ERR(udev->mmio);
	udev->mmio_pa = res->start;

	magic = readl(udev->mmio + URMA_REG_MAGIC);
	if (magic != URMA_MAGIC_EXPECTED) {
		dev_err(dev, "unexpected URMA_MAGIC 0x%08x\n", magic);
		return -ENODEV;
	}

	if (of_property_read_u64(dev->of_node, "ub,remote-base", &udev->remote_pa))
		udev->remote_pa = 0x60000000ULL;
	if (of_property_read_u64(dev->of_node, "ub,remote-size", &udev->remote_sz))
		udev->remote_sz = 0x4000ULL;

	udev->remote = devm_ioremap(dev, udev->remote_pa, udev->remote_sz);
	if (!udev->remote)
		return -ENOMEM;

	init_completion(&udev->done);
	atomic_set(&udev->irq_count, 0);

	udev->irq = platform_get_irq(pdev, 0);
	if (udev->irq < 0)
		return udev->irq;

	ret = devm_request_irq(dev, udev->irq, ub_urma_isr, 0, "ub_urma", udev);
	if (ret) {
		dev_err(dev, "request_irq(%d) failed: %d\n", udev->irq, ret);
		return ret;
	}

	udev->misc.minor = MISC_DYNAMIC_MINOR;
	udev->misc.name  = "ub_urma";
	udev->misc.fops  = &ub_urma_fops;
	ret = misc_register(&udev->misc);
	if (ret)
		return ret;

	g_udev = udev;
	platform_set_drvdata(pdev, udev);
	dev_info(dev, "ub_urma: probed huawei,ub-urma mmio=0x%llx remote=0x%llx irq=%d magic=0x%08x\n",
		 (unsigned long long)udev->mmio_pa, (unsigned long long)udev->remote_pa,
		 udev->irq, magic);
	return 0;
}

static void ub_urma_remove(struct platform_device *pdev)
{
	struct ub_urma_dev *udev = platform_get_drvdata(pdev);
	if (udev) {
		misc_deregister(&udev->misc);
		g_udev = NULL;
	}
}

static const struct of_device_id ub_urma_of_match[] = {
	{ .compatible = "huawei,ub-urma" },
	{ }
};
MODULE_DEVICE_TABLE(of, ub_urma_of_match);

static struct platform_driver ub_urma_driver = {
	.probe  = ub_urma_probe,
	.remove = ub_urma_remove,
	.driver = {
		.name           = "ub_urma",
		.of_match_table = ub_urma_of_match,
	},
};
module_platform_driver(ub_urma_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("aura-sim");
MODULE_DESCRIPTION("UB Remote Memory & URMA MMIO platform driver for ARM64 Linux");
