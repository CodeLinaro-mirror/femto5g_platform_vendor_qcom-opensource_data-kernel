/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 */
/*
 * qc_anonymize.h - kernel log anonymization level (same API as modem / user space)
 *
 *   if (get_qc_anonymize_type() == QC_NO_ANONYMIZE)
 *       pr_info("gsb: dst %pI4\n", &daddr);
 *   else
 *       pr_info("gsb: dst X\n");
 *
 * The value is set by featflagd through
 * /sys/module/qc_anonymize/parameters/type. Default QC_NO_ANONYMIZE.
 */
#ifndef _QC_ANONYMIZE_KERNEL_H
#define _QC_ANONYMIZE_KERNEL_H

#include <linux/compiler.h>

#ifndef QC_ANONYMIZE_E_TYPE_DEFINED
#define QC_ANONYMIZE_E_TYPE_DEFINED
typedef enum {
	QC_NO_ANONYMIZE      = 0,
	QC_PARTIAL_ANONYMIZE = 1,	/* reserved */
	QC_ANONYMIZE         = 2
} qc_anonymize_e_type;
#endif

#ifdef FEATURE_ANONYMIZE_IP_ADDR

extern int qc_anonymize_type;

static inline qc_anonymize_e_type get_qc_anonymize_type(void)
{
	int v = READ_ONCE(qc_anonymize_type);

	return (v == QC_ANONYMIZE || v == QC_PARTIAL_ANONYMIZE) ?
		(qc_anonymize_e_type)v : QC_NO_ANONYMIZE;
}

#else

static inline qc_anonymize_e_type get_qc_anonymize_type(void)
{
	return QC_NO_ANONYMIZE;
}

#endif /* FEATURE_ANONYMIZE_IP_ADDR */

#endif /* _QC_ANONYMIZE_KERNEL_H */
