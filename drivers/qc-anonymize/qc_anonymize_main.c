// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */
/*
 * qc_anonymize - holds the runtime log anonymization level for kernel code.
 *
 * Written only by featflagd (user "system") via
 *   /sys/module/qc_anonymize/parameters/type
 * Accepted values: 0 (QC_NO_ANONYMIZE), 2 (QC_ANONYMIZE). 1 is reserved.
 * Default QC_NO_ANONYMIZE.
 */
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>

#define FEATURE_ANONYMIZE_IP_ADDR
#include "qc_anonymize.h"

int qc_anonymize_type = QC_NO_ANONYMIZE;
EXPORT_SYMBOL(qc_anonymize_type);

static int type_set(const char *val, const struct kernel_param *kp)
{
	int v, ret;

	ret = kstrtoint(val, 0, &v);
	if (ret)
		return ret;
	if (v != QC_NO_ANONYMIZE && v != QC_ANONYMIZE)
		return -EINVAL;
	if (READ_ONCE(qc_anonymize_type) != v)
		pr_info("type %d -> %d\n", READ_ONCE(qc_anonymize_type), v);
	WRITE_ONCE(qc_anonymize_type, v);
	return 0;
}

static int type_get(char *buf, const struct kernel_param *kp)
{
	return sysfs_emit(buf, "%d\n", READ_ONCE(qc_anonymize_type));
}

static const struct kernel_param_ops type_ops = {
	.set = type_set,
	.get = type_get,
};

/* 0644 root; tmpfiles changes group to "system" and mode 0664 */
module_param_cb(type, &type_ops, NULL, 0644);
MODULE_PARM_DESC(type, "log anonymization level: 0=none (default), 2=anonymize");

static int __init qc_anonymize_init(void)
{
	return 0;
}

static void __exit qc_anonymize_exit(void)
{
}

module_init(qc_anonymize_init);
module_exit(qc_anonymize_exit);

MODULE_DESCRIPTION("QTI runtime log anonymization level");
MODULE_LICENSE("GPL");
