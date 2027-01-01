obj-m += ub_urma.o
KDIR ?= /workspace/arm64-kbuild/root/usr/src/linux-headers-6.12.107+deb13-arm64

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- PAHOLE=true modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- clean
