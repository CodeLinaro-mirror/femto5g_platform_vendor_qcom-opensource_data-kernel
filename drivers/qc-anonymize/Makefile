# SPDX-License-Identifier: GPL-2.0-only
#
# Out-of-tree module qc_anonymize.ko (same style as generic-sw-bridge).
# Consumers (e.g. gsb) add Module.symvers of this module to
# KBUILD_EXTRA_SYMBOLS and include qc_anonymize.h.
#
KERNEL_SRC ?= /lib/modules/$(shell uname -r)/build

obj-m += qc_anonymize.o
qc_anonymize-objs := qc_anonymize_main.o

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) modules $(KBUILD_OPTIONS)

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) clean
