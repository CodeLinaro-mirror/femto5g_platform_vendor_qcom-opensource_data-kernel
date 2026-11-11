#
# Copyright (c) 2017, The Linux Foundation. All rights reserved.
#
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 2 and
# only version 2 as published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

#
# Makefile for generic software bridge module.
#
KERNEL_SRC ?= /lib/modules/$(shell uname -r)/build
obj-m += gsb.o
MY_CFLAGS += -g
ccflags-y += ${MY_CFLAGS}

# Runtime IP log anonymization (opt-in, see drivers/qc-anonymize).
# QC_ANONYMIZE_INC: dir with qc_anonymize.h and the Module.symvers of
# qc_anonymize.ko (staged by the qc-anonymize recipe). When set,
# FEATURE_ANONYMIZE_IP_ADDR is enabled and modpost resolves
# get_qc_anonymize_type() from that Module.symvers. Otherwise full
# addresses are logged as before.
ifneq ($(QC_ANONYMIZE_INC),)
ccflags-y += -I$(QC_ANONYMIZE_INC) -DFEATURE_ANONYMIZE_IP_ADDR
KBUILD_EXTRA_SYMBOLS += $(QC_ANONYMIZE_INC)/Module.symvers
endif
CC += ${MY_CFLAGS}

KVER = $(KERNEL_VERSION)
ifeq ($(KVER),$(filter 5.4%,$(KVER)))
ccflags-y += -DISKERNEL5_4
endif

ifeq ($(KVER),$(filter 5.15%,$(KVER)))
ccflags-y += -DISKERNEL5_4 -DISKERNEL5_15
endif

gsb-objs := \
	generic_sw_bridge_main.o
all:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) modules $(KBUILD_OPTIONS)

debug:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) modules $(KBUILD_OPTIONS) EXTRA_CFLAGS="$(MY_CFLAGS)"

modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(shell pwd) modules_install

clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(PWD) clean
