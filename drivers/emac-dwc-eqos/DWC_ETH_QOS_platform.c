/* Copyright (c) 2017-2019, The Linux Foundation. All rights reserved.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 and
 * only version 2 as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * This file contain content copied from Synopsis driver,
 * provided under the license below
 */
/* =========================================================================
 * The Synopsys DWC ETHER QOS Software Driver and documentation (hereinafter
 * "Software") is an unsupported proprietary work of Synopsys, Inc. unless
 * otherwise expressly agreed to in writing between Synopsys and you.
 *
 * The Software IS NOT an item of Licensed Software or Licensed Product under
 * any End User Software License Agreement or Agreement for Licensed Product
 * with Synopsys or any supplement thereto.  Permission is hereby granted,
 * free of charge, to any person obtaining a copy of this software annotated
 * with this license and the Software, to deal in the Software without
 * restriction, including without limitation the rights to use, copy, modify,
 * merge, publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so, subject
 * to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THIS SOFTWARE IS BEING DISTRIBUTED BY SYNOPSYS SOLELY ON AN "AS IS" BASIS
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE HEREBY DISCLAIMED. IN NO EVENT SHALL SYNOPSYS BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
 * DAMAGE.
 * =========================================================================
 */
/*!@file: DWC_ETH_QOS.c
 * @brief: Driver functions.
 */
#include "DWC_ETH_QOS_yheader.h"
#include "DWC_ETH_QOS_ipa.h"

void *ipc_emac_log_ctxt;
void *ipc_emac_log_ctxt_low;
int emac_enable_ipc_low;
#define MAX_PROC_SIZE 1024
char tmp_buff[MAX_PROC_SIZE];


#define EMAC_DEFAULT_BIT_ADDRESSING 32
#define EMAC_36_BIT_ADDRESSING 36
#define EMAC_64_BIT_ADDRESSING 64

#define MAC_ADDR_CFG_FPATH "/data/emac_config.ini"

#define PHY_LOOPBACK_1000 0x4140
#define PHY_LOOPBACK_100 0x6100
#define PHY_LOOPBACK_10 0x4100

#define DYNAMIC_FILTER_BIT 4

static UCHAR dev_addr[ETH_ALEN] = {0, 0x55, 0x7b, 0xb5, 0x7d, 0xf7};
struct DWC_ETH_QOS_res_data dwc_eth_qos_res_data = {0, };
static struct msm_bus_scale_pdata *emac_bus_scale_vec = NULL;

UCHAR config_dev_addr[ETH_ALEN];

ULONG dwc_eth_qos_base_addr;
ULONG dwc_rgmii_io_csr_base_addr;
ULONG tlmm_central_base_addr;
struct DWC_ETH_QOS_prv_data *gDWC_ETH_QOS_prv_data;
struct emac_emb_smmu_cb_ctx emac_emb_smmu_ctx = {0};

#define INVALID_MODULE_PARAM_VAL 0xFFFFFFFF
static struct qmp_pkt pkt;
static char qmp_buf[MAX_QMP_MSG_SIZE + 1] = {0};
extern int create_pps_interrupt_info_device_node(dev_t *pps_dev_t,
	struct cdev** pps_cdev, struct class** pps_class,
	char *pps_dev_node_name);
extern int remove_pps_interrupt_info_device_node(struct DWC_ETH_QOS_prv_data *pdata);

void DWC_ETH_QOS_phy_power_off(struct DWC_ETH_QOS_prv_data *pdata);
int DWC_ETH_QOS_phy_power_on(struct DWC_ETH_QOS_prv_data *pdata);
void DWC_ETH_QOS_reset_phy_enable_interrupt(struct DWC_ETH_QOS_prv_data *pdata);
void DWC_ETH_QOS_free_gpios(void);
int DWC_ETH_QOS_create_sysfs(struct platform_device *pdev);
int DWC_ETH_QOS_remove_sysfs(struct platform_device *pdev);
static void print_loopback_detail(enum loopback_mode loopback);
static void setup_config_registers(struct DWC_ETH_QOS_prv_data *pdata,
				   int speed, int duplex, int mode);
void mac_loopback_config(struct DWC_ETH_QOS_prv_data *pdata, int mode);
static int phy_digital_loopback_config(
	struct DWC_ETH_QOS_prv_data *pdata, int speed, int config);
void DWC_ETH_QOS_fix_mac_speed(struct DWC_ETH_QOS_prv_data *pdata,
						unsigned int speed);

static char err_names[10][14] = {"PHY_RW_ERR",
	"PHY_DET_ERR",
	"CRC_ERR",
	"RECEIVE_ERR",
	"OVERFLOW_ERR",
	"FBE_ERR",
	"RBU_ERR",
	"TDU_ERR",
	"DRIBBLE_ERR",
	"WDT_ERR",
};


static DECLARE_WAIT_QUEUE_HEAD(mac_rec_wq);
static bool mac_rec_wq_flag;

int ipa_offload_en = 1;
module_param(ipa_offload_en, int, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);
MODULE_PARM_DESC(ipa_offload_en,
		 "Enable IPA offload [0-DISABLE, 1-ENABLE]");

static char *phy_intf = "";
module_param(phy_intf, charp, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);
MODULE_PARM_DESC(phy_intf, "phy interface [rgmii, rmii, mii]");

static uint phy_intf_bypass_mode = INVALID_MODULE_PARAM_VAL;
module_param(phy_intf_bypass_mode, uint, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);
MODULE_PARM_DESC(phy_intf_bypass_mode,
		 "Phy interface bypass mode [1-Non-ID, 0-ID]");

int phy_interrupt_en = 1;
module_param(phy_interrupt_en, int, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP);
MODULE_PARM_DESC(phy_interrupt_en,
		"Enable PHY interrupt [0-DISABLE, 1-ENABLE]");

struct ip_params pparams = {0};
#ifdef DWC_ETH_QOS_BUILTIN
static int __init set_early_ethernet_ipv4(char *ipv4_addr_in)
{
	int ret = 1;
	pparams.is_valid_ipv4_addr = false;

	if (!ipv4_addr_in)
		return ret;

	strlcpy(pparams.ipv4_addr_str, ipv4_addr_in, sizeof(pparams.ipv4_addr_str));
	EMACDBG("Early ethernet IPv4 addr: %s\n", pparams.ipv4_addr_str);

	ret = in4_pton(pparams.ipv4_addr_str, -1,
				(u8*)&pparams.ipv4_addr.s_addr, -1, NULL);
	if (ret != 1 || pparams.ipv4_addr.s_addr == 0) {
		EMACERR("Invalid ipv4 address programmed: %s\n", ipv4_addr_in);
		return ret;
	}

	pparams.is_valid_ipv4_addr = true;
	return ret;
}
__setup("eipv4=", set_early_ethernet_ipv4);

static int __init set_early_ethernet_ipv6(char* ipv6_addr_in)
{
	int ret = 1;
	pparams.is_valid_ipv6_addr = false;

	if (!ipv6_addr_in)
		return ret;

	strlcpy(pparams.ipv6_addr_str, ipv6_addr_in, sizeof(pparams.ipv6_addr_str));
	EMACDBG("Early ethernet IPv6 addr: %s\n", pparams.ipv6_addr_str);

	ret = in6_pton(pparams.ipv6_addr_str, -1,
				   (u8 *)&pparams.ipv6_addr.ifr6_addr.s6_addr32, -1, NULL);
	if (ret != 1 || pparams.ipv6_addr.ifr6_addr.s6_addr32 == 0)  {
		EMACERR("Invalid ipv6 address programmed: %s\n", ipv6_addr_in);
		return ret;
	}

	pparams.is_valid_ipv6_addr = true;
	return ret;
}
__setup("eipv6=", set_early_ethernet_ipv6);

static int __init set_early_ethernet_mac(char* mac_addr)
{
	int ret = 1;
	bool valid_mac = false;

	pparams.is_valid_mac_addr = false;
	if(!mac_addr)
		return ret;

	valid_mac = mac_pton(mac_addr, pparams.mac_addr);
	if(!valid_mac)
		goto fail;

	valid_mac = is_valid_ether_addr(pparams.mac_addr);
	if (!valid_mac)
		goto fail;

	pparams.is_valid_mac_addr = true;
	return ret;

fail:
	EMACERR("Invalid Mac address programmed: %s\n", mac_addr);
	return ret;
}
__setup("ermac=", set_early_ethernet_mac);

static int __init set_early_ethernet_debug_hm(char *debug_hm_in)
{
	pparams.is_debug_hm_enabled = false;

	if (!debug_hm_in)
		return 1;

	if (*debug_hm_in == '1') {
		pparams.is_debug_hm_enabled = true;
		EMACDBG("debug_hm enabled\n");
	}

	return 1;
}

__setup("edbghm=", set_early_ethernet_debug_hm);
#endif

static ssize_t read_io_macro_reg_dump(struct file *file,
	char __user *user_buf, size_t count, loff_t *ppos)
{
	struct DWC_ETH_QOS_prv_data *pdata = file->private_data;
	unsigned int len = 0, buf_len = 2000;
	char* buf;
	ssize_t ret_cnt;
	int phydata = 0;
	int i = 0;

	if (!pdata) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

        len += scnprintf(buf + len, buf_len - len,
					 "\n************* IO Macro Reg dump *************\n");

	for (i = 0; i < DWC_ETH_QOS_rgmii_io_macro_num_of_regs(pdata->emac_hw_version_type); i++) {
	   phydata = ioread32((void*) RGMII_IO_BASE_ADDRESS+(i*4));
	   len += scnprintf(buf + len, buf_len - len,
						"IOMacro-Reg:(0x%02x)=0x%08x\n",
						i*4, phydata);
	}

	if (len > buf_len) {
		EMACERR(" %s (len > buf_len) buffer not sufficient\n",__func__);
		len = buf_len;
	}

	ret_cnt = simple_read_from_buffer(user_buf, count, ppos, buf, len);
	kfree(buf);
	return ret_cnt;
}

static ssize_t read_phy_reg_dump(struct file *file,
	char __user *user_buf, size_t count, loff_t *ppos)
{
	struct DWC_ETH_QOS_prv_data *pdata = file->private_data;
	unsigned int len = 0, buf_len = 2000;
	char* buf;
	ssize_t ret_cnt;
	int phydata = 0;
	int i = 0;

	if (!pdata || !pdata->phydev) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	if (pdata->phy_state == PHY_IS_OFF) {
		EMACDBG("Phy is in off state phy dump is not possible\n");
		return -EOPNOTSUPP;
	}

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	len += scnprintf(buf + len, buf_len - len,
					 "\n************* PHY Reg dump *************\n");

	for (i = 0; i < 32; i++) {
		DWC_ETH_QOS_mdio_read_direct(pdata, pdata->phyaddr, i, &phydata);
		len += scnprintf(buf + len, buf_len - len,
					 "MII-Reg:(0x%02x)=0x%08x\n",
					 i, phydata);
	}

	if (len > buf_len) {
		EMACERR(" %s (len > buf_len) buffer not sufficient\n",__func__);
		len = buf_len;
	}

	ret_cnt = simple_read_from_buffer(user_buf, count, ppos, buf, len);
	kfree(buf);
	return ret_cnt;
}

static const struct file_operations fops_phy_reg_dump = {
	.read = read_phy_reg_dump,
	.open = simple_open,
	.owner = THIS_MODULE,
	.llseek = default_llseek,
};

static const struct file_operations fops_io_macro_reg_dump = {
	.read = read_io_macro_reg_dump,
	.open = simple_open,
	.owner = THIS_MODULE,
	.llseek = default_llseek,
};

static ssize_t read_phy_off(struct device *dev,
			    struct device_attribute *attr,
			    char *user_buf)
{
	struct net_device *netdev = to_net_dev(dev);

	if (!netdev) {
		EMACDBG("netdev is NULL\n");
		return -EINVAL;
	}

	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(netdev);

	if (!pdata) {
		EMACERR("netdev: 0x%p pdata: 0x%p\n");
		return -EINVAL;
	}

	if (pdata->current_phy_mode == DISABLE_PHY_IMMEDIATELY)
		return snprintf(user_buf, BUFF_SZ,
				"Disable phy immediately enabled\n");
	else if (pdata->current_phy_mode == ENABLE_PHY_IMMEDIATELY)
		return snprintf(user_buf, BUFF_SZ,
				 "Enable phy immediately enabled\n");
	else if (pdata->current_phy_mode == DISABLE_PHY_AT_SUSPEND_ONLY) {
		return snprintf(user_buf, BUFF_SZ,
				"%s %s",
				 "Disable Phy at suspend",
				 " & do not enable at resume enabled\n");
	} else if (pdata->current_phy_mode ==
		 DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
		return snprintf(user_buf, BUFF_SZ,
				"%s %s",
				 "Disable Phy at suspend",
				 " & enable at resume enabled\n");
	} else if (pdata->current_phy_mode == DISABLE_PHY_ON_OFF)
		return snprintf(user_buf, BUFF_SZ,
				 "Disable phy on/off disabled\n");
	else
		return snprintf(user_buf, BUFF_SZ,
					"Invalid Phy State\n");
}

static ssize_t phy_off_config(struct device *dev,
			      struct device_attribute *attr,
			      const char *user_buf, size_t count)
{
	s8 config = 0;
	struct net_device *ndev = to_net_dev(dev);
	unsigned int phydata = 0;

	if (!ndev) {
		EMACDBG("ndev is NULL\n");
		return -EINVAL;
	}

	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(ndev);

	if (!pdata) {
		EMACERR("netdev: 0x%p pdata: 0x%p\n");
		return -EINVAL;
	}

	if (kstrtos8(user_buf, 0, &config)) {
		EMACDBG("Error in reading option from user\n");
		return -EINVAL;
	}
	if (config > DISABLE_PHY_ON_OFF || config < DISABLE_PHY_IMMEDIATELY) {
		EMACDBG("Invalid option =%d\n", config);
		return -EINVAL;
	}
	if (config == pdata->current_phy_mode) {
		EMACDBG("No effect as duplicate config\n");
		return -EPERM;
	}
	if (config == DISABLE_PHY_IMMEDIATELY) {
		pdata->current_phy_mode = DISABLE_PHY_IMMEDIATELY;
	//make phy off
		if (pdata->current_loopback == ENABLE_PHY_LOOPBACK) {
			/* If Phy loopback is enabled
			 *  Disabled It before phy off
			 */
			phy_digital_loopback_config(pdata,
						    pdata->loopback_speed, 0);
			EMACDBG("Disable phy Loopback\n");
			pdata->current_loopback = DISABLE_LOOPBACK;
		}

		/*Backup phy related data*/
		if (pdata->phydev && pdata->phydev->autoneg == AUTONEG_DISABLE) {
			pdata->backup_autoneg = pdata->phydev->autoneg;
			DWC_ETH_QOS_mdio_read_direct(pdata,
						     pdata->phyaddr,
						     MII_BMCR, &pdata->backup_bmcr);
		} else {
			pdata->backup_autoneg = AUTONEG_ENABLE;
		}

		if (pdata->phydev) {
			if (DWC_ETH_QOS_is_phy_link_up(pdata)) {
				EMACERR("Post Link down before PHY off\n");
				netif_carrier_off(ndev);
				phy_mac_interrupt(pdata->phydev, LINK_DOWN);
			}
		}

		DWC_ETH_QOS_phy_power_off(pdata);
	}
	else if (config == ENABLE_PHY_IMMEDIATELY) {
		pdata->current_phy_mode = ENABLE_PHY_IMMEDIATELY;
		//make phy on
		DWC_ETH_QOS_phy_power_on(pdata);
		DWC_ETH_QOS_reset_phy_enable_interrupt(pdata);

		if(pdata->irq_flag == 0) {
			enable_irq(pdata->phy_irq);
			pdata->irq_flag = 1;
		}

		if (pdata->backup_autoneg == AUTONEG_DISABLE) {
			pdata->phydev->autoneg = pdata->backup_autoneg;
			phy_write(pdata->phydev, MII_BMCR, pdata->backup_bmcr);
		}
		if (pdata->phy_loopback_flag == 1) {
			/*If Phy loopback is enabled , enabled It again*/
			phy_digital_loopback_config(pdata,
						    pdata->loopback_speed, 1);
			EMACDBG("Enabling Phy loopback again");
			pdata->current_loopback = ENABLE_PHY_LOOPBACK;
		}

	} else if (config == DISABLE_PHY_AT_SUSPEND_ONLY) {
		pdata->current_phy_mode = DISABLE_PHY_AT_SUSPEND_ONLY;
	} else if (config == DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
		pdata->current_phy_mode = DISABLE_PHY_SUSPEND_ENABLE_RESUME;
	} else if (config == DISABLE_PHY_ON_OFF) {
		pdata->current_phy_mode = DISABLE_PHY_ON_OFF;
	} else {
		EMACDBG("Invalid option\n");
		return -EINVAL;
	}
	return count;
}

static void setup_config_registers(struct DWC_ETH_QOS_prv_data *pdata,
				   int speed, int duplex, int mode)
{
	struct net_device *dev = pdata->dev;
	struct hw_if_struct *hw_if = &pdata->hw_if;
	struct phy_device *phydev = pdata->phydev;
	u32 reg_val;

	EMACDBG("Speed=%d,dupex=%d,mode=%d\n", speed, duplex, mode);

	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (mode > DISABLE_LOOPBACK && !DWC_ETH_QOS_is_phy_link_up(pdata)) {
			/*If Link is Down & need to enable Loopback*/
			EMACDBG("Enable Lower Up Flag & disable phy dev\n");
			EMACDBG("IRQ so that Rx/Tx can happen before Link down\n");
			netif_carrier_on(dev);
			/*Disable phy interrupt by Link/Down by cable plug in/out*/
                	if(pdata->irq_flag == 1) {
				disable_irq(pdata->phy_irq);
				pdata->irq_flag = 0;
			}
		} else if (mode > DISABLE_LOOPBACK &&
				DWC_ETH_QOS_is_phy_link_up(pdata)) {
			EMACDBG("Only disable phy irq Link is UP\n");
			/*Since link is up no need to set Lower UP flag*/
			/*Disable phy interrupt by Link/Down by cable plug in/out*/
			if(pdata->irq_flag == 1) {
				disable_irq(pdata->phy_irq);
				pdata->irq_flag = 0;
			}
		} else if (mode == DISABLE_LOOPBACK &&
			!DWC_ETH_QOS_is_phy_link_up(pdata)) {
			EMACDBG("Disable Lower Up as Link is down\n");
			if(pdata->irq_flag == 0) {
				enable_irq(pdata->phy_irq);
				pdata->irq_flag = 1;
			}
		}
	}

	if (duplex)
		hw_if->set_full_duplex();
	else
		hw_if->set_half_duplex();

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy)
		phydev->duplex = duplex;

	pdata->oldduplex = duplex;

	switch (speed) {
	case SPEED_1000:
		pr_info("SPEED_1000");
		hw_if->set_gmii_speed();
		break;
	case SPEED_100:
		pr_info("SPEED_100");
		hw_if->set_mii_speed_100();
		break;
	case SPEED_10:
		pr_info("SPEED_10");
		hw_if->set_mii_speed_10();
		break;
	default:
		speed = SPEED_UNKNOWN;
		EMACDBG("unknown speed\n");
		break;
	}

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy)
		pdata->phydev->speed = speed;

	pdata->speed  = speed;

	if (mode > DISABLE_LOOPBACK && pdata->ipa_enabled) {
		MTL_RQDCM0R_RGRD(reg_val);
		//disable dynamic filtering
		reg_val &= ~(1 << DYNAMIC_FILTER_BIT);
		reg_val |= IPA_RX_TO_DMA_CH_MAP_NUM;
		MTL_RQDCM0R_RGWR(reg_val);
		EMACINFO("Mapped queue 0 to channel 1\n");
	} else {
		MTL_RQDCM0R_RGRD(reg_val);
		//enable dynamic filtering
		reg_val |= (1 << DYNAMIC_FILTER_BIT);
		reg_val &= ~IPA_RX_TO_DMA_CH_MAP_NUM;
		MTL_RQDCM0R_RGWR(reg_val);
		EMACINFO("Mapped queue 0 to channel 0\n");
	}

	if (pdata->speed != SPEED_UNKNOWN)
		DWC_ETH_QOS_fix_mac_speed(pdata, pdata->speed);

	if (mode > DISABLE_LOOPBACK) {
		if (mode == ENABLE_MAC_LOOPBACK ||
		    mode == ENABLE_IO_MACRO_LOOPBACK)
			rgmii_io_macro_config_update(pdata, RGMII_CONFIG_LOOPBACK_EN);
	} else if (mode == DISABLE_LOOPBACK) {
		if (pdata->emac_hw_version_type == EMAC_HW_v2_3_2 ||
		    pdata->emac_hw_version_type == EMAC_HW_v2_1_2)
			rgmii_io_macro_config_update(pdata, 0);
	}
	EMACDBG("End");
}

static ssize_t loopback_handling_config(struct device *dev,
			      struct device_attribute *attr,
			      const char *user_buf, size_t count)
{
	char *in_buf;
	int buf_len = 2000;
	unsigned long ret;
	int config = 0;
	unsigned int val = 0;
	int err;
	struct net_device *ndev = to_net_dev(dev);

	if (!ndev) {
		EMACDBG("ndev is NULL");
		return -EINVAL;
	}

	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(ndev);

	if (!pdata) {
		EMACERR("netdev: 0x%p pdata: 0x%p");
		return -EINVAL;
	}

	if(pdata->current_phy_mode == DISABLE_PHY_IMMEDIATELY)
		return -EOPNOTSUPP;

	int speed = 0;

	ret = sscanf(user_buf, "%d %d", &config,  &speed);
	if (config > DISABLE_LOOPBACK && ret != 2) {
		EMACERR("Speed is also needed while enabling loopback\n");
		return -EINVAL;
	}
	if (config < DISABLE_LOOPBACK || config > ENABLE_PHY_LOOPBACK) {
		EMACERR("Invalid config =%d\n", config);
		return -EINVAL;
	}
	if (config == ENABLE_PHY_LOOPBACK &&
	    dwc_eth_qos_res_data.mac2mac_en) {
		EMACERR("Not supported with Mac2Mac enabled\n");
		return -EOPNOTSUPP;
	}

	if (config == ENABLE_PHY_LOOPBACK &&
	    dwc_eth_qos_res_data.ext_phy) {
		EMACERR("Not supported with ext phy enabled\n");
		return -EOPNOTSUPP;
	}

	/*Argument validation*/
	if (config == ENABLE_IO_MACRO_LOOPBACK ||
	    config == ENABLE_MAC_LOOPBACK || config == ENABLE_PHY_LOOPBACK) {
		if (speed != SPEED_1000 && speed != SPEED_100 &&
		    speed != SPEED_10)
			return -EINVAL;
	}

	if (config == pdata->current_loopback) {
		switch (config) {
		case DISABLE_LOOPBACK:
			EMACINFO("Loopback is already disabled\n");
			break;
		case ENABLE_IO_MACRO_LOOPBACK:
			EMACINFO("Loopback is already Enabled as ");
			EMACINFO("IO MACRO LOOPBACK\n");
			break;
		case ENABLE_MAC_LOOPBACK:
			EMACINFO("Loopback is already Enabled as ");
			EMACINFO("MAC LOOPBACK\n");
			break;
		case ENABLE_PHY_LOOPBACK:
			EMACINFO("Loopback is already Enabled as ");
			EMACINFO("PHY LOOPBACK\n");
			break;
		}
		return -EINVAL;
	}
	/*If request to enable loopback & some other loopback already enabled*/
	if (config != DISABLE_LOOPBACK &&
	    pdata->current_loopback > DISABLE_LOOPBACK) {
		EMACINFO("Loopback is already enabled\n");
		print_loopback_detail(pdata->current_loopback);
		return -EINVAL;
	}
	EMACINFO("enable loopback = %d with link speed = %d backup now\n",
		   config, speed);

	/*Backup speed & duplex before Enabling Loopback */
	if (pdata->current_loopback == DISABLE_LOOPBACK &&
	    config > DISABLE_LOOPBACK) {
		/*Backup old speed & duplex*/
		pdata->backup_speed = pdata->speed;
		if (dwc_eth_qos_res_data.mac2mac_en || dwc_eth_qos_res_data.ext_phy)
			pdata->backup_duplex = pdata->oldduplex;
		else
			pdata->backup_duplex = pdata->phydev->duplex;
	}
	/*Backup BMCR before Enabling Phy LoopbackLoopback */
	if (pdata->current_loopback == DISABLE_LOOPBACK &&
	    config == ENABLE_PHY_LOOPBACK)
		DWC_ETH_QOS_mdio_read_direct(pdata, pdata->phyaddr, MII_BMCR,
				&pdata->bmcr_backup);

	if (config == DISABLE_LOOPBACK)
		setup_config_registers(pdata, pdata->backup_speed,
				       pdata->backup_duplex, 0);
	else
		setup_config_registers(pdata, speed, DUPLEX_FULL, config);

	switch (config) {
	case DISABLE_LOOPBACK:
		EMACINFO("Request to Disable Loopback\n");
		if (pdata->current_loopback == ENABLE_IO_MACRO_LOOPBACK) {
			rgmii_io_macro_loopback_config(pdata, 0);
		}
		else if (pdata->current_loopback == ENABLE_MAC_LOOPBACK) {
			mac_loopback_config(pdata, 0);
			RGMII_CONFIG_2_TX_TO_RX_LOOPBACK_EN_UDFWR(0x0);
		}
		else if (pdata->current_loopback == ENABLE_PHY_LOOPBACK) {
			phy_digital_loopback_config(pdata,
						    pdata->backup_speed, 0);
			pdata->phy_loopback_flag = 0;
		}
		break;
	case ENABLE_IO_MACRO_LOOPBACK:
		EMACINFO("Request to Enable IO MACRO LOOPBACK\n");
		rgmii_io_macro_loopback_config(pdata, 1);
		break;
	case ENABLE_MAC_LOOPBACK:
		EMACINFO("Request to Enable MAC LOOPBACK\n");
		RGMII_CONFIG_2_TX_TO_RX_LOOPBACK_EN_UDFWR(0x1);
		mac_loopback_config(pdata, 1);
		break;
	case ENABLE_PHY_LOOPBACK:
		EMACINFO("Request to Enable PHY LOOPBACK\n");
		phy_digital_loopback_config(pdata, speed, 1);
		pdata->loopback_speed = speed;
		pdata->phy_loopback_flag = 1;
		break;
	default:
		EMACINFO("Invalid Loopback=%d\n", config);
		break;
	}

	pdata->current_loopback = config;
	kfree(in_buf);
	return count;
}

static ssize_t read_loopback_config(struct device *dev,
			    struct device_attribute *attr,
			    char *user_buf)
{
	struct net_device *ndev = to_net_dev(dev);
	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(ndev);

	if (pdata->current_loopback == DISABLE_LOOPBACK)
		return scnprintf(user_buf, BUFF_SZ,
						"Loopback is Disabled\n");
	else if (pdata->current_loopback == ENABLE_IO_MACRO_LOOPBACK)
		return scnprintf(user_buf, BUFF_SZ,
						"Current Loopback is IO MACRO LOOPBACK\n");
	else if (pdata->current_loopback == ENABLE_MAC_LOOPBACK)
		return scnprintf(user_buf, BUFF_SZ,
						"Current Loopback is MAC LOOPBACK\n");
	else if (pdata->current_loopback == ENABLE_PHY_LOOPBACK)
		return scnprintf(user_buf, BUFF_SZ,
						"Current Loopback is PHY LOOPBACK\n");
	else
		return scnprintf(user_buf, BUFF_SZ,
						"Invalid LOOPBACK Config\n");
}

static ssize_t read_ext_phy_link_status(struct device *dev,
			    struct device_attribute *attr,
			    char *user_buf)
{
	if(dwc_eth_qos_res_data.ext_phy_link)
		return scnprintf(user_buf, 100,
				"Link is Up");
	else
		return scnprintf(user_buf, 100,
				"Link is Down");
}

static ssize_t write_ext_phy_link_status(struct device *dev,
			      struct device_attribute *attr,
			      const char *user_buf, size_t count)
{
	char *in_buf;
	int buf_len = 2000;
	unsigned long ret;
	int link = 0;
	int speed = 0;
	int duplex = 0;
	unsigned int val = 0;
	int err;
	struct net_device *ndev = to_net_dev(dev);
	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(ndev);
	struct hw_if_struct *hw_if = &pdata->hw_if;

	ret = sscanf(user_buf, "%d", &link);
	EMACINFO("link status = %d\n", link);

	if(dwc_eth_qos_res_data.ext_phy_link == link)
		return count;

	dwc_eth_qos_res_data.ext_phy_link = link;
	if(link == 1) {
		switch (dwc_eth_qos_res_data.ext_phy_speed) {
			case SPEED_1000:
				hw_if->set_gmii_speed();
				break;
			case SPEED_100:
				hw_if->set_mii_speed_100();
				break;
			case SPEED_10:
				hw_if->set_mii_speed_10();
				break;
			default:
				speed = SPEED_UNKNOWN;
				EMACDBG("unknown speed\n");
				break;
		}
		pdata->speed = dwc_eth_qos_res_data.ext_phy_speed;
		DWC_ETH_QOS_fix_mac_speed(pdata, dwc_eth_qos_res_data.ext_phy_speed);
		netif_carrier_on(ndev);
		if (pdata->ipa_enabled && netif_running(ndev))
				 DWC_ETH_QOS_ipa_offload_event_handler(pdata, EV_PHY_LINK_UP);
		pdata->hw_if.start_mac_tx_rx();
	} else if (link == 0){
		if (pdata->ipa_enabled)
			DWC_ETH_QOS_ipa_offload_event_handler(pdata, EV_PHY_LINK_DOWN);
		pdata->hw_if.stop_mac_tx_rx();
		netif_carrier_off(ndev);
		DWC_ETH_QOS_set_clk_and_bus_config(pdata, SPEED_10);
	}
	return count;
}

static DEVICE_ATTR(phy_off, 0644,
	read_phy_off, phy_off_config);

static DEVICE_ATTR(loopback_enable_mode, 0644,
	read_loopback_config, loopback_handling_config);

static DEVICE_ATTR(ext_phy_link_status, 0644,
	read_ext_phy_link_status, write_ext_phy_link_status);

static ssize_t write_ipc_emac_log_ctxt_low(struct file *file,
	const char __user *buf, size_t count, loff_t *data)
{
	int tmp = 0;
	if(count > MAX_PROC_SIZE)
		count = MAX_PROC_SIZE;
	if(copy_from_user(tmp_buff, buf, count))
		return -EFAULT;
	if (sscanf(tmp_buff, "%du", &tmp) < 0)
		pr_err("sscanf failed\n");
	else {
		if (tmp) {
			if (!ipc_emac_log_ctxt_low) {
				ipc_emac_log_ctxt_low = ipc_log_context_create(IPCLOG_STATE_PAGES, "emac_low", 0);
			}
			if (!ipc_emac_log_ctxt_low) {
				pr_err("failed to create ipc emac low context\n");
				return -EFAULT;
			}
		}
		else {
			if (ipc_emac_log_ctxt_low)
				ipc_log_context_destroy(ipc_emac_log_ctxt_low);
			ipc_emac_log_ctxt_low = NULL;
		}
	}
	emac_enable_ipc_low = tmp;
	return count;

}

static const struct file_operations fops_ipc_emac_log_ctxt_low = {
	.write = write_ipc_emac_log_ctxt_low,
	.open = simple_open,
	.owner = THIS_MODULE,
	.llseek = default_llseek,
};

static ssize_t read_mac_recovery_enable(struct file *file, char __user *usr_buf,
					size_t count, loff_t *f_pos)
{
	char *buf;
	unsigned int len = 0, buf_len = 6000;
	ssize_t ret_cnt;

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
			return -ENOMEM;

	if (!gDWC_ETH_QOS_prv_data) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_RW_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[PHY_RW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_DET_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[PHY_DET_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"CRC_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[CRC_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RECEIVE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[RECEIVE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"OVERFLOW_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[OVERFLOW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"FBE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[FBE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RBU_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[RBU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"TDU_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[TDU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"DRIBBLE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[DRIBBLE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"WDT_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[WDT_ERR]);

	if (len > buf_len)
		len = buf_len;

	EMACDBG("%s", buf);
	ret_cnt = simple_read_from_buffer(usr_buf, count, f_pos, buf, len);
	kfree(buf);
	return ret_cnt;
}



static ssize_t DWC_ETH_QOS_test_mac_recovery(struct file *file,
					const char __user *user_buf,
					size_t count, loff_t *ppos)
{
	unsigned char in_buf[4] = {0};
	int ret, err, chan;

	if (!gDWC_ETH_QOS_prv_data) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	if (sizeof(in_buf) < count) {
		EMACERR("emac string is too long - count=%u\n", count);
		return -EFAULT;
	}

	memset(in_buf, 0,  sizeof(in_buf));
	ret = copy_from_user(in_buf, user_buf, count);

	err = in_buf[0] - '0';

	chan = in_buf[2] - '0';

	DWC_ETH_QOS_handle_mac_err(gDWC_ETH_QOS_prv_data, err, chan);

	return count;
}

void mac_loopback_config(struct DWC_ETH_QOS_prv_data *pdata, int mode)
{
	u32 read_value = (u32)readl_relaxed(dwc_eth_qos_base_addr + MAC_CONFIGURATION);
	/* Set loopback mode */
	if (mode == 1)
		read_value |= MAC_LM;
	else
		read_value &= ~MAC_LM;
	writel_relaxed(read_value, dwc_eth_qos_base_addr + MAC_CONFIGURATION);
}

static int phy_digital_loopback_config(
	struct DWC_ETH_QOS_prv_data *pdata, int speed, int config)
{
	int phydata = 0;

	if (config == 1) {
		EMACINFO("Request for phy digital loopback enable\n");
		switch (speed) {
		case SPEED_1000:
			phydata = PHY_LOOPBACK_1000;
			break;
		case SPEED_100:
			phydata = PHY_LOOPBACK_100;
			break;
		case SPEED_10:
			phydata = PHY_LOOPBACK_10;
			break;
		default:
			EMACERR("Invalid link speed\n");
			break;
		}
	} else if (config == 0) {
		EMACINFO("Request for phy digital loopback disable\n");
		if (pdata->bmcr_backup) {
			if(!pdata->phy_intr_en) {
				if(pdata->phydev->state == PHY_HALTED)
					pdata->backup_bmcr |= LINK_DOWN_STATE;
				else
					pdata->backup_bmcr &= ~LINK_DOWN_STATE;
			}
			phydata = pdata->bmcr_backup;
		} else
			phydata = 0x1140;
	} else {
		EMACERR("Invalid option\n");
		return -EINVAL;
	}
	if (phydata != 0) {
		if (pdata->phydev) {
			phy_write(pdata->phydev, MII_BMCR, phydata);
			EMACINFO("write done for phy loopback\n");
		} else {
			EMACINFO("Phy dev is NULL\n");
		}
	}
	return 0;
}

void DWC_ETH_QOS_fix_mac_speed(struct DWC_ETH_QOS_prv_data *pdata,
						unsigned int speed)
{
	DWC_ETH_QOS_set_clk_and_bus_config(pdata, speed);
	DWC_ETH_QOS_configure_io_macro_dll_settings(pdata);
}
static void print_loopback_detail(enum loopback_mode loopback)
{
	switch (loopback) {
	case DISABLE_LOOPBACK:
		EMACINFO("Loopback is disabled\n");
		break;
	case ENABLE_IO_MACRO_LOOPBACK:
		EMACINFO("Loopback is Enabled as IO MACRO LOOPBACK\n");
		break;
	case ENABLE_MAC_LOOPBACK:
		EMACINFO("Loopback is Enabled as MAC LOOPBACK\n");
		break;
	case ENABLE_PHY_LOOPBACK:
		EMACINFO("Loopback is Enabled as PHY LOOPBACK\n");
		break;
	default:
		EMACINFO("Invalid Loopback=%d\n", loopback);
		break;
	}
}

static const struct file_operations fops_mac_rec = {
	.read = read_mac_recovery_enable,
	.write= DWC_ETH_QOS_test_mac_recovery,
	.open = simple_open,
	.owner = THIS_MODULE,
	.llseek = default_llseek,
};

static ssize_t write_skip_auto_resume(struct file *file,
					const char __user *user_buf,
					size_t count, loff_t *ppos)
{
	int tmp = 0;
	if (!gDWC_ETH_QOS_prv_data) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}
	if(count > MAX_PROC_SIZE)
		count = MAX_PROC_SIZE;
	if(copy_from_user(tmp_buff, user_buf, count))
		return -EFAULT;
	if (sscanf(tmp_buff, "%du", &tmp) < 0)
		pr_err("sscanf failed\n");
	else {
		gDWC_ETH_QOS_prv_data->skip_ipa_autoresume = tmp;
	}
	return count;
}

static const struct file_operations fops_skip_auto_resume = {
	.write = write_skip_auto_resume,
	.open = simple_open,
	.owner = THIS_MODULE,
	.llseek = default_llseek,
};

int DWC_ETH_QOS_create_debugfs(struct DWC_ETH_QOS_prv_data *pdata)
{
	static struct dentry *node = NULL;
	static struct dentry *ipc_emac_log_low= NULL;
	static struct dentry *mac_rec;
	static struct dentry *skip_auto_resume= NULL;

	if(!pdata) {
		EMACERR( "Null Param %s \n", __func__);
		return -1;
	}

	pdata->debugfs_dir = debugfs_create_dir("eth", NULL);

	if (!pdata->debugfs_dir) {
		EMACERR( "Cannot create debugfs dir %d \n", (int)pdata->debugfs_dir);
		return -ENOMEM;
	}

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		node = debugfs_create_file("phy_reg_dump", S_IRUSR, pdata->debugfs_dir,
					pdata, &fops_phy_reg_dump);
		if (!node || IS_ERR(node)) {
			EMACERR( "Cannot create debugfs phy_reg_dump %d \n", (int)node);
			goto fail;
		}
	}

        node = debugfs_create_file("io_macro_reg_dump", S_IRUSR, pdata->debugfs_dir,
				pdata, &fops_io_macro_reg_dump);
	if (!node || IS_ERR(node)) {
		EMACERR( "Cannot create debugfs io_macro_reg_dump %d \n", (int)node);
		goto fail;
	}

	ipc_emac_log_low = debugfs_create_file("ipc_emac_log_low", 0220, pdata->debugfs_dir,
				pdata, &fops_ipc_emac_log_ctxt_low);
	if (!ipc_emac_log_low || IS_ERR(ipc_emac_log_low)) {
		EMACERR( "Cannot create debugfs ipc_emac_log_low %d \n", (int)ipc_emac_log_low);
		goto fail;
	}

	mac_rec = debugfs_create_file("test_mac_recovery", 0400,
					 pdata->debugfs_dir, pdata, &fops_mac_rec);

	if (!mac_rec || IS_ERR(mac_rec)) {
		EMACERR("Can't create mac_rec directory\n");
		goto fail;
	}

	skip_auto_resume = debugfs_create_file("skip_auto_resume", 0220, pdata->debugfs_dir,
				pdata, &fops_skip_auto_resume);
	if (!skip_auto_resume || IS_ERR(skip_auto_resume)) {
		EMACERR( "Cannot create debugfs skip_auto_resume %d \n", (int)skip_auto_resume);
		goto fail;
	}

	return 0;

fail:
	debugfs_remove_recursive(pdata->debugfs_dir);
	return -ENOMEM;
}

int DWC_ETH_QOS_cleanup_debugfs(struct DWC_ETH_QOS_prv_data *pdata)
{
	if(!pdata) {
		EMACERR("Null Param %s \n", __func__);
		return -1;
	}

	if (pdata->debugfs_dir) {
		debugfs_remove_recursive(pdata->debugfs_dir);
		pdata->debugfs_dir = NULL;
	}

	EMACDBG("EMAC debugfs Deleted Successfully \n");
	return 0;
}

void DWC_ETH_QOS_init_all_fptrs(struct DWC_ETH_QOS_prv_data *pdata)
{
	DWC_ETH_QOS_init_function_ptrs_dev(&pdata->hw_if);
	DWC_ETH_QOS_init_function_ptrs_desc(&pdata->desc_if);
}

#ifdef PER_CH_INT
static int DWC_ETH_QOS_get_per_ch_config(struct platform_device *pdev)
{
	int ret = 0;
	struct resource *resource;

	/* Per channel Tx interrtups */
	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"tx-ch0-intr");
	if (!resource) {
		EMACERR("get tx-ch0-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.tx_ch_intr[0] = resource->start;
	EMACDBG("tx-ch0-intr = %d\n", dwc_eth_qos_res_data.tx_ch_intr[0]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"tx-ch1-intr");
	if (!resource) {
		EMACERR("get tx-ch1-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.tx_ch_intr[1] = resource->start;
	EMACDBG("tx-ch1-intr = %d\n", dwc_eth_qos_res_data.tx_ch_intr[1]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"tx-ch2-intr");
	if (!resource) {
		EMACERR("get tx-ch2-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.tx_ch_intr[2] = resource->start;
	EMACDBG("tx-ch2-intr = %d\n", dwc_eth_qos_res_data.tx_ch_intr[2]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"tx-ch3-intr");
	if (!resource) {
		EMACERR("get tx-ch3-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.tx_ch_intr[3] = resource->start;
	EMACDBG("tx-ch3-intr = %d\n", dwc_eth_qos_res_data.tx_ch_intr[3]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"tx-ch4-intr");
	if (!resource) {
		EMACERR("get tx-ch4-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.tx_ch_intr[4] = resource->start;
	EMACDBG("tx-ch4-intr = %d\n", dwc_eth_qos_res_data.tx_ch_intr[4]);

	/* Per channel Rx Interrupts */
	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"rx-ch0-intr");
	if (!resource) {
		EMACERR("get rx-ch0-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.rx_ch_intr[0] = resource->start;
	EMACDBG("rx-ch0-intr = %d\n", dwc_eth_qos_res_data.rx_ch_intr[0]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"rx-ch1-intr");
	if (!resource) {
		EMACERR("get rx-ch1-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.rx_ch_intr[1] = resource->start;
	EMACDBG("rx-ch1-intr = %d\n", dwc_eth_qos_res_data.rx_ch_intr[1]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"rx-ch2-intr");
	if (!resource) {
		EMACERR("get rx-ch2-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.rx_ch_intr[2] = resource->start;
	EMACDBG("rx-ch2-intr = %d\n", dwc_eth_qos_res_data.rx_ch_intr[2]);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"rx-ch3-intr");
	if (!resource) {
		EMACERR("get rx-ch3-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.rx_ch_intr[3] = resource->start;
	EMACDBG("rx-ch3-intr = %d\n", dwc_eth_qos_res_data.rx_ch_intr[3]);

err_out:
	return ret;
}
#endif

#ifndef DWC_ETH_QOS_EMULATION_PLATFORM
static int DWC_ETH_QOS_get_bus_config(struct platform_device *pdev)
{
	int out_cnt, in_cnt;
	emac_bus_scale_vec = msm_bus_cl_get_pdata(pdev);
	if (!emac_bus_scale_vec) {
		EMACERR("unable to get bus scaling vector\n");
		return -1;
	}

	EMACDBG("bus name: %s\n", emac_bus_scale_vec->name);
	EMACDBG("num of paths: %d\n", emac_bus_scale_vec->usecase->num_paths);
	EMACDBG("num of use cases: %d\n", emac_bus_scale_vec->num_usecases);

	for (out_cnt=0; out_cnt<emac_bus_scale_vec->num_usecases; out_cnt++) {
		EMACDBG("use case[%d] parameters:\n", out_cnt);
		for (in_cnt=0; in_cnt<emac_bus_scale_vec->usecase->num_paths; in_cnt++)
			EMACDBG("src_port:%d dst_port:%d ab:%llu ib:%llu \n",
				emac_bus_scale_vec->usecase[out_cnt].vectors[in_cnt].src,
				emac_bus_scale_vec->usecase[out_cnt].vectors[in_cnt].dst,
				emac_bus_scale_vec->usecase[out_cnt].vectors[in_cnt].ab,
				emac_bus_scale_vec->usecase[out_cnt].vectors[in_cnt].ib);
	}

	return 0;
}
#endif

static int DWC_ETH_QOS_get_io_macro_config(struct platform_device *pdev)
{
	int ret = 0;
	const char *io_macro_phy_intf = phy_intf;
	struct device_node *dev_node = NULL;
	dwc_eth_qos_res_data.io_macro_tx_mode_non_id = phy_intf_bypass_mode;

	dev_node = of_find_node_by_name(pdev->dev.of_node, "io-macro-info");
	if (dev_node == NULL) {
		EMACERR("Failed to find io-macro-info node from device tree\n");
		ret = -EIO;
		goto err_out;
	}

	if (phy_intf_bypass_mode != 0 && phy_intf_bypass_mode != 1) {
		ret = of_property_read_u32(
			dev_node, "io-macro-bypass-mode",
			&dwc_eth_qos_res_data.io_macro_tx_mode_non_id);
		if (ret < 0) {
			EMACERR("Unable to read bypass mode value from device tree\n");
			goto err_out;
		}
	}
	EMACDBG("io-macro-bypass-mode = %d\n", dwc_eth_qos_res_data.io_macro_tx_mode_non_id);

	if (strlen(io_macro_phy_intf) == 0) {
		ret = of_property_read_string(dev_node, "io-interface", &io_macro_phy_intf);
		if (ret < 0) {
			EMACERR("Failed to read io mode cfg from device tree\n");
			goto err_out;
		}
	}
	if (strcasecmp(io_macro_phy_intf, "rgmii") == 0) {
		dwc_eth_qos_res_data.io_macro_phy_intf = RGMII_MODE;
		EMACDBG("io_macro_phy_intf = %d\n", dwc_eth_qos_res_data.io_macro_phy_intf);
	} else if (strcasecmp(io_macro_phy_intf, "rmii") == 0) {
		dwc_eth_qos_res_data.io_macro_phy_intf = RMII_MODE;
		EMACDBG("io_macro_phy_intf = %d\n", dwc_eth_qos_res_data.io_macro_phy_intf);
	} else if (strcasecmp(io_macro_phy_intf, "mii") == 0) {
		dwc_eth_qos_res_data.io_macro_phy_intf = MII_MODE;
		EMACDBG("io_macro_phy_intf = %d\n", dwc_eth_qos_res_data.io_macro_phy_intf);
	} else {
		dwc_eth_qos_res_data.io_macro_phy_intf = RGMII_MODE;
		EMACERR("Incorrect io mode cfg set in device tree, setting it to RGMII\n");
	}

err_out:
	return ret;
}

static int DWC_ETH_QOS_get_phy_intr_config(struct platform_device *pdev)
{
	int ret = 0;
	struct resource *resource = NULL;
	EMACDBG("Enter\n");

	dwc_eth_qos_res_data.phy_intr = platform_get_irq_byname(pdev, "phy-intr");

	EMACDBG("Received IRQ number:%d\n",dwc_eth_qos_res_data.phy_intr);

	EMACDBG("Exit\n");
	return ret;
}

static void DWC_ETH_QOS_configure_gpio_pins(struct platform_device *pdev)
{
	struct pinctrl *pinctrl;
	struct pinctrl_state *mdc_state;
	struct pinctrl_state *mdio_state;

	struct pinctrl_state *rgmii_txd0_state;
	struct pinctrl_state *rgmii_txd1_state;
	struct pinctrl_state *rgmii_txd2_state;
	struct pinctrl_state *rgmii_txd3_state;
	struct pinctrl_state *rgmii_txc_state;
	struct pinctrl_state *rgmii_tx_ctl_state;

	struct pinctrl_state *rgmii_rxd0_state;
	struct pinctrl_state *rgmii_rxd1_state;
	struct pinctrl_state *rgmii_rxd2_state;
	struct pinctrl_state *rgmii_rxd3_state;
	struct pinctrl_state *rgmii_rxc_state;
	struct pinctrl_state *rgmii_rx_ctl_state;
	struct pinctrl_state *emac_phy_reset_state;
	struct pinctrl_state *emac_phy_intr_state;
	struct pinctrl_state *emac_pps_0;

	int ret = 0;

	EMACDBG("Enter\n");

	if (dwc_eth_qos_res_data.is_pinctrl_names) {

		pinctrl = devm_pinctrl_get(&pdev->dev);
		if (IS_ERR_OR_NULL(pinctrl)) {
			ret = PTR_ERR(pinctrl);
			EMACERR("Failed to get pinctrl, err = %d\n", ret);
			return;
		}
		EMACDBG("get pinctrl succeed\n");

		if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_2_0 ||
			dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_1_2 ||
			dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_3_1) {
			/* PPS0 pin */
			emac_pps_0 = pinctrl_lookup_state(pinctrl, EMAC_PIN_PPS0);
			if (IS_ERR_OR_NULL(emac_pps_0)) {
				ret = PTR_ERR(emac_pps_0);
				EMACERR("Failed to get emac_pps_0, err = %d\n", ret);
				return;
			}
			EMACDBG("Get emac_pps_0 succeed\n");
			ret = pinctrl_select_state(pinctrl, emac_pps_0);
			if (ret) EMACERR("Unable to set emac_pps_0 state, err = %d\n", ret);
			else EMACDBG("Set emac_pps_0 succeed\n");

			if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_2_0) {
				return;
			}
		}

		/* MDIO Pin ctlrs*/
		mdc_state = pinctrl_lookup_state(pinctrl, EMAC_MDC);
		if (IS_ERR_OR_NULL(mdc_state)) {
			ret = PTR_ERR(mdc_state);
			EMACERR("Failed to get mdc_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get mdc_state succeed\n");
		ret = pinctrl_select_state(pinctrl, mdc_state);
		if (ret)
			EMACERR("Unable to set mdc_state state, err = %d\n", ret);
		else
			EMACDBG("Set mdc_state succeed\n");

		mdio_state = pinctrl_lookup_state(pinctrl, EMAC_MDIO);
		if (IS_ERR_OR_NULL(mdc_state)) {
			ret = PTR_ERR(mdc_state);
			EMACERR("Failed to get mdio_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get mdio_state succeed\n");
		ret = pinctrl_select_state(pinctrl, mdio_state);
		if (ret)
			EMACERR("Unable to set mdio_state state, err = %d\n", ret);
		else
			EMACDBG("Set mdio_state succeed\n");


		/* RGMII Tx Pin ctlrs */
		rgmii_txd0_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TXD0);
		if (IS_ERR_OR_NULL(rgmii_txd0_state)) {
			ret = PTR_ERR(rgmii_txd0_state);
			EMACERR("Failed to get rgmii_txd0_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_txd0_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_txd0_state);
		if (ret)
			EMACERR("Unable to set rgmii_txd0_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_txd0_state succeed\n");

		rgmii_txd1_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TXD1);
		if (IS_ERR_OR_NULL(rgmii_txd1_state)) {
			ret = PTR_ERR(rgmii_txd1_state);
			EMACERR("Failed to get rgmii_txd1_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_txd1_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_txd1_state);
		if (ret)
			EMACERR("Unable to set rgmii_txd1_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_txd1_state succeed\n");

		rgmii_txd2_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TXD2);
		if (IS_ERR_OR_NULL(rgmii_txd2_state)) {
			ret = PTR_ERR(rgmii_txd2_state);
			EMACERR("Failed to get rgmii_txd2_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_txd2_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_txd2_state);
		if (ret)
			EMACERR("Unable to set rgmii_txd2_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_txd2_state succeed\n");

		rgmii_txd3_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TXD3);
		if (IS_ERR_OR_NULL(rgmii_txd3_state)) {
			ret = PTR_ERR(rgmii_txd3_state);
			EMACERR("Failed to get rgmii_txd3_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_txd3_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_txd3_state);
		if (ret)
			EMACERR("Unable to set rgmii_txd3_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_txd3_state succeed\n");

		rgmii_txc_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TXC);
		if (IS_ERR_OR_NULL(rgmii_txc_state)) {
			ret = PTR_ERR(rgmii_txc_state);
			EMACERR("Failed to get rgmii_txc_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_txc_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_txc_state);
		if (ret)
			EMACERR("Unable to set rgmii_txc_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_txc_state succeed\n");

		rgmii_tx_ctl_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_TX_CTL);
		if (IS_ERR_OR_NULL(rgmii_tx_ctl_state)) {
			ret = PTR_ERR(rgmii_tx_ctl_state);
			EMACERR("Failed to get rgmii_tx_ctl_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_tx_ctl_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_tx_ctl_state);
		if (ret)
			EMACERR("Unable to set rgmii_tx_ctl_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_tx_ctl_state succeed\n");

		/* RGMII Rx Pin ctlrs */
		rgmii_rxd0_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RXD0);
		if (IS_ERR_OR_NULL(rgmii_rxd0_state)) {
			ret = PTR_ERR(rgmii_rxd0_state);
			EMACERR("Failed to get rgmii_rxd0_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rxd0_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rxd0_state);
		if (ret)
			EMACERR("Unable to set rgmii_rxd0_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rxd0_state succeed\n");

		rgmii_rxd1_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RXD1);
		if (IS_ERR_OR_NULL(rgmii_rxd1_state)) {
			ret = PTR_ERR(rgmii_rxd1_state);
			EMACERR("Failed to get rgmii_rxd1_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rxd1_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rxd1_state);
		if (ret)
			EMACERR("Unable to set rgmii_rxd1_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rxd1_state succeed\n");

		rgmii_rxd2_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RXD2);
		if (IS_ERR_OR_NULL(rgmii_rxd2_state)) {
			ret = PTR_ERR(rgmii_rxd2_state);
			EMACERR("Failed to get rgmii_rxd2_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rxd2_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rxd2_state);
		if (ret)
			EMACERR("Unable to set rgmii_rxd2_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rxd2_state succeed\n");

		rgmii_rxd3_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RXD3);
		if (IS_ERR_OR_NULL(rgmii_rxd3_state)) {
			ret = PTR_ERR(rgmii_rxd3_state);
			EMACERR("Failed to get rgmii_rxd3_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rxd3_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rxd3_state);
		if (ret)
			EMACERR("Unable to set rgmii_rxd3_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rxd3_state succeed\n");

		rgmii_rxc_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RXC);
		if (IS_ERR_OR_NULL(rgmii_rxc_state)) {
			ret = PTR_ERR(rgmii_rxc_state);
			EMACERR("Failed to get rgmii_rxc_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rxc_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rxc_state);
		if (ret)
			EMACERR("Unable to set rgmii_rxc_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rxc_state succeed\n");

		rgmii_rx_ctl_state = pinctrl_lookup_state(pinctrl, EMAC_RGMII_RX_CTL);
		if (IS_ERR_OR_NULL(rgmii_rx_ctl_state)) {
			ret = PTR_ERR(rgmii_rx_ctl_state);
			EMACERR("Failed to get rgmii_rx_ctl_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get rgmii_rx_ctl_state succeed\n");
		ret = pinctrl_select_state(pinctrl, rgmii_rx_ctl_state);
		if (ret)
			EMACERR("Unable to set rgmii_rx_ctl_state state, err = %d\n", ret);
		else
			EMACDBG("Set rgmii_rx_ctl_state succeed\n");

		emac_phy_intr_state = pinctrl_lookup_state(pinctrl, EMAC_PHY_INTR);
		if (IS_ERR_OR_NULL(emac_phy_intr_state)) {
			ret = PTR_ERR(emac_phy_intr_state);
			EMACERR("Failed to get emac_phy_intr_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get emac_phy_intr_state succeed\n");
		ret = pinctrl_select_state(pinctrl, emac_phy_intr_state);
		if (ret)
			EMACERR("Unable to set emac_phy_intr_state state, err = %d\n", ret);
		else
			EMACDBG("Set emac_phy_intr_state succeed\n");

		emac_phy_reset_state = pinctrl_lookup_state(pinctrl, EMAC_PHY_RESET);
		if (IS_ERR_OR_NULL(emac_phy_reset_state)) {
			ret = PTR_ERR(emac_phy_reset_state);
			EMACERR("Failed to get emac_phy_reset_state, err = %d\n", ret);
			return;
		}
		EMACDBG("Get emac_phy_reset_state succeed\n");
		ret = pinctrl_select_state(pinctrl, emac_phy_reset_state);
		if (ret)
			EMACERR("Unable to set emac_phy_reset_state state, err = %d\n", ret);
		else
			EMACDBG("Set emac_phy_reset_state succeed\n");
	}

	EMACDBG("Exit\n");

	return;
}

static int DWC_ETH_QOS_get_dts_config(struct platform_device *pdev)
{
	struct resource *resource = NULL;
	int ret = 0;

	resource = platform_get_resource_byname(pdev, IORESOURCE_MEM,
			"emac-base");
	if (!resource) {
		EMACERR("get emac-base resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.emac_mem_base = resource->start;
	dwc_eth_qos_res_data.emac_mem_size = resource_size(resource);
	EMACDBG("emac-base = 0x%x, size = 0x%x\n",
			dwc_eth_qos_res_data.emac_mem_base,
			dwc_eth_qos_res_data.emac_mem_size);

	resource = platform_get_resource_byname(pdev, IORESOURCE_MEM,
			"rgmii-base");
	if (!resource) {
		EMACERR("get rgmii-base resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.rgmii_mem_base = resource->start;
	dwc_eth_qos_res_data.rgmii_mem_size = resource_size(resource);
	EMACDBG("rgmii-base = 0x%x, size = 0x%x\n",
			dwc_eth_qos_res_data.rgmii_mem_base,
			dwc_eth_qos_res_data.rgmii_mem_size);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"sbd-intr");
	if (!resource) {
		EMACERR("get sbd-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.sbd_intr = resource->start;
	EMACDBG("sbd-intr = %d\n", dwc_eth_qos_res_data.sbd_intr);

	resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"lpi-intr");
	if (!resource) {
		EMACERR("get lpi-intr resource failed\n");
		ret = -ENODEV;
		goto err_out;
	}
	dwc_eth_qos_res_data.lpi_intr = resource->start;
	EMACDBG("lpi-intr = %d\n", dwc_eth_qos_res_data.lpi_intr);

	if (of_property_read_bool(pdev->dev.of_node, "emac-core-version")) {
		/* Read emac core version value from dtsi */
		ret = of_property_read_u32(pdev->dev.of_node, "emac-core-version",
				&dwc_eth_qos_res_data.emac_hw_version_type);
		if (ret) {
			EMACDBG(":cannot read emac-hw-ver!\n");
			BUG();
		}
	}

	EMACDBG(": emac_core_version = %d\n", dwc_eth_qos_res_data.emac_hw_version_type);

	if (of_property_read_bool(pdev->dev.of_node, "dma-bit-mask")) {
		//read dma-bit-mask value from dtsi
		ret = of_property_read_u32(pdev->dev.of_node, "dma-bit-mask",
						&dwc_eth_qos_res_data.bit_mask);
		//success
		if (!ret) {
			EMACDBG("dma-bit-mask read successful\n");
			dwc_eth_qos_res_data.is_bit_mask = 1;
		} else {
			dwc_eth_qos_res_data.is_bit_mask = 0;
		}
	}

	if (of_property_read_bool(pdev->dev.of_node, "qcom,pps_lpass_conn"))
		dwc_eth_qos_res_data.pps_lpass_conn_en = true;

	if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_3_1) {

		resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
			"ptp_pps_irq_0");
		if (!resource) {
			EMACERR("get ptp_pps_irq_0 resource failed\n");
			ret = -ENODEV;
			goto err_out;
		}
		dwc_eth_qos_res_data.ptp_pps_avb_class_a_irq = resource->start;
		EMACDBG("ptp_pps_avb_class_a_irq = %d\n",
			dwc_eth_qos_res_data.ptp_pps_avb_class_a_irq);

		resource = platform_get_resource_byname(pdev, IORESOURCE_IRQ,
				"ptp_pps_irq_1");
		if (!resource) {
			EMACERR("get ptp_pps_irq_1 resource failed\n");
			ret = -ENODEV;
			goto err_out;
		}
		dwc_eth_qos_res_data.ptp_pps_avb_class_b_irq = resource->start;
		EMACDBG("ptp_pps_avb_class_b_irq = %d\n", dwc_eth_qos_res_data.ptp_pps_avb_class_b_irq);
	}

	if (of_property_read_bool(pdev->dev.of_node, "ext-phy"))
		dwc_eth_qos_res_data.ext_phy = 1;

	if (of_property_read_u32(pdev->dev.of_node, "ext-phy-speed",
				 &dwc_eth_qos_res_data.ext_phy_speed))
		dwc_eth_qos_res_data.ext_phy_speed = -1;
	else
		EMACINFO("ext-phy-speed = %d\n",
			   dwc_eth_qos_res_data.ext_phy_speed);

	dwc_eth_qos_res_data.early_eth_en = 0;
	if(!dwc_eth_qos_res_data.ext_phy) {
		if(pparams.is_valid_mac_addr &&
	    	(pparams.is_valid_ipv4_addr || pparams.is_valid_ipv6_addr)) {
			/* For 1000BASE-T mode, auto-negotiation is required and
			always used to establish a link.
			Configure phy and MAC in 100Mbps mode with autoneg disable
			as link up takes more time with autoneg enabled  */
			dwc_eth_qos_res_data.early_eth_en = 1;
			EMACINFO("Early ethernet is enabled\n");
		}
	}

	dwc_eth_qos_res_data.phyad_change = 0;

	if (of_property_read_bool(pdev->dev.of_node, "qcom,phyad_change"))
		dwc_eth_qos_res_data.phyad_change = 1;

	ret = DWC_ETH_QOS_get_io_macro_config(pdev);
	if (ret)
		goto err_out;

#ifndef DWC_ETH_QOS_EMULATION_PLATFORM
	ret = DWC_ETH_QOS_get_bus_config(pdev);
	if (ret)
		goto err_out;
#endif

	if (of_property_read_bool(pdev->dev.of_node, "mac2mac"))
		dwc_eth_qos_res_data.mac2mac_en = 1;

	/* Get rgmii interface speed for mac2c from device tree */
	if (of_property_read_u32(pdev->dev.of_node, "mac2mac-rgmii-speed",
				 &dwc_eth_qos_res_data.mac2mac_rgmii_speed))
		dwc_eth_qos_res_data.mac2mac_rgmii_speed = -1;
	else
		EMACINFO("mac2mac rgmii speed = %d\n",
			   dwc_eth_qos_res_data.mac2mac_rgmii_speed);

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		ret = DWC_ETH_QOS_get_phy_intr_config(pdev);
		if (ret)
			goto err_out;
	}

#ifdef PER_CH_INT
	ret = DWC_ETH_QOS_get_per_ch_config(pdev);
#endif

	if(!dwc_eth_qos_res_data.ext_phy && !dwc_eth_qos_res_data.mac2mac_en) {
		if (of_property_read_bool(pdev->dev.of_node, "qcom,phy-intr-redirect")) {
			dwc_eth_qos_res_data.is_gpio_phy_intr_redirect = true;
			EMACDBG("qcom,phy-intr-redirect 124 present\n");
		}

		if (of_property_read_bool(pdev->dev.of_node, "qcom,phy-reset")) {
			dwc_eth_qos_res_data.is_gpio_phy_reset = true;
			EMACDBG("qcom,phy-reset present\n");
		}
	}

	if (of_property_read_bool(pdev->dev.of_node, "pinctrl-names")) {
		dwc_eth_qos_res_data.is_pinctrl_names = true;
		EMACDBG("qcom,pinctrl-names present\n");
	}

	/*read qcom,phy-reset-delay-msecs value from dtsi */
	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (of_property_read_u32_array(
			pdev->dev.of_node,"qcom,phy-reset-delay-msecs",
			dwc_eth_qos_res_data.phy_reset_delay_msecs,2)) {
			//resource qcom,phy-reset-delay-msecs is not present, set delay to 1ms
			dwc_eth_qos_res_data.phy_reset_delay_msecs[0] = 0;
			dwc_eth_qos_res_data.phy_reset_delay_msecs[1] = 0;
		}
	}

	if (of_property_read_bool(pdev->dev.of_node, "qcom,ptp_over_udp_en"))
		dwc_eth_qos_res_data.ptp_over_udp_en = true;

	return ret;

err_out:
	if (emac_bus_scale_vec)
		msm_bus_cl_clear_pdata(emac_bus_scale_vec);
	return ret;
}

static void DWC_ETH_QOS_iounmap(void)
{
	if (dwc_eth_qos_base_addr)
		iounmap((void __iomem *)dwc_eth_qos_base_addr);

	dwc_eth_qos_base_addr = NULL;

	if (dwc_rgmii_io_csr_base_addr)
		iounmap((void __iomem *)dwc_rgmii_io_csr_base_addr);

	dwc_rgmii_io_csr_base_addr = NULL;

}

static int DWC_ETH_QOS_ioremap(void)
{
	int ret = 0;

	dwc_eth_qos_base_addr = NULL;
	dwc_rgmii_io_csr_base_addr = NULL;

	dwc_eth_qos_base_addr = (ULONG)ioremap(
	   dwc_eth_qos_res_data.emac_mem_base,
	   dwc_eth_qos_res_data.emac_mem_size);
	if ((void __iomem *)dwc_eth_qos_base_addr == NULL) {
		EMACERR("cannot map emac reg memory, aborting\n");
		ret = -EIO;
		goto err_out_map_failed;
	}
	EMACDBG("ETH_QOS_BASE_ADDR = %#lx\n",
			dwc_eth_qos_base_addr);

	dwc_rgmii_io_csr_base_addr = (ULONG)ioremap(
	   dwc_eth_qos_res_data.rgmii_mem_base,
	   dwc_eth_qos_res_data.rgmii_mem_size);
	if ((void __iomem *)dwc_rgmii_io_csr_base_addr == NULL) {
		EMACERR("cannot map rgmii reg memory, aborting\n");
		ret = -EIO;
		goto err_out_rgmii_map_failed;
	}
	EMACDBG("ETH_QOS_RGMII_IO_BASE_ADDR = %#lx\n",
			dwc_rgmii_io_csr_base_addr);

	return ret;

err_out_rgmii_map_failed:
	DWC_ETH_QOS_iounmap();

err_out_map_failed:
	return ret;
}

int DWC_ETH_QOS_update_rgmii_tx_drv_strength(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = 0;
	struct resource *resource = NULL;
	unsigned long tlmm_central_base = 0;
	unsigned long tlmm_central_size = 0;

	resource = platform_get_resource_byname(pdata->pdev, IORESOURCE_MEM,
			"tlmm-central-base");
	if (!resource) {
           EMACINFO("Resource tlmm-central-base not found \n");
           goto err_out;
	}

	tlmm_central_base = resource->start;
	tlmm_central_size = resource_size(resource);
	EMACDBG("tlmm_central_base = 0x%x, size = 0x%x\n",
			tlmm_central_base, tlmm_central_size);


	tlmm_central_base_addr = (ULONG)ioremap(
	   tlmm_central_base, tlmm_central_size);
	if ((void __iomem *)tlmm_central_base_addr == NULL) {
		EMACERR("cannot map dwc_tlmm_central reg memory, aborting\n");
		ret = -EIO;
		goto err_out;
	}
	EMACDBG("dwc_tlmm_central = %#lx\n", tlmm_central_base_addr);

	EMACINFO("IOMACRO pads voltage: %u uV\n", dwc_eth_qos_res_data.reg_rgmii_io_pads_voltage);

	switch (dwc_eth_qos_res_data.reg_rgmii_io_pads_voltage)
	{
		case 1500000:
		case 1800000:
			{
			   switch (pdata->emac_hw_version_type)
			   {
			      case EMAC_HW_v2_0_0:
			      case EMAC_HW_v2_2_0:
			      case EMAC_HW_v2_3_2:
				 {
				       TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_WR(
						 TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_16mA,
						 TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_16mA,
						 TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_16mA);
					TLMM_RGMII_RX_HV_MODE_CTL_RGWR(0x0);
				 }
				 break;
			      default:
				 break;
			   }
			}
			break;
		case 2500000:
			{
				switch (pdata->emac_hw_version_type)
				{
					case EMAC_HW_v2_0_0:
					case EMAC_HW_v2_2_0:
						{
							if (pdata->always_on_phy) {
								TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_WR(
									TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_16mA,
									TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_14mA,
									TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_14mA);
							} else if (pdata->phydev) {
								if (pdata->phydev->phy_id == ATH8035_PHY_ID){
									TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_WR(
										TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_14mA,
										TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_14mA,
										TLMM_RGMII_HDRV_PULL_CTL1_TX_HDRV_14mA);
								}
							}
						}
						break;
					default:
							break;
				}
			}
			break;
		default:
			break;
	}

err_out:
	if (tlmm_central_base_addr)
		iounmap((void __iomem *)tlmm_central_base_addr);

	return ret;
}

int DWC_ETH_QOS_qmp_mailbox_init(struct DWC_ETH_QOS_prv_data *pdata)
{
	pdata->qmp_mbox_client = devm_kzalloc(
	   &pdata->pdev->dev, sizeof(*pdata->qmp_mbox_client), GFP_KERNEL);

	if (pdata->qmp_mbox_client == NULL || IS_ERR(pdata->qmp_mbox_client)){
		EMACERR("qmp alloc client failed\n");
		return -1;
	}

	pdata->qmp_mbox_client->dev = &pdata->pdev->dev;
	pdata->qmp_mbox_client->tx_block = true;
	pdata->qmp_mbox_client->tx_tout = 1000;
	pdata->qmp_mbox_client->knows_txdone = false;

	pdata->qmp_mbox_chan = mbox_request_channel(pdata->qmp_mbox_client, 0);

	if (IS_ERR(pdata->qmp_mbox_chan)) {
		devm_kfree(&pdata->pdev->dev, pdata->qmp_mbox_client);
		EMACERR("qmp reuest channel failed\n");
		return -1;
	}

	return 0;
}

int DWC_ETH_QOS_qmp_mailbox_send_message(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = 0;

	memset(&qmp_buf[0], 0, MAX_QMP_MSG_SIZE + 1);

	snprintf(qmp_buf, MAX_QMP_MSG_SIZE, "{class:ctile, pc:0}");

	pkt.size = ((size_t)strlen(qmp_buf) + 0x3) & ~0x3;
	pkt.data = qmp_buf;

	ret = mbox_send_message(pdata->qmp_mbox_chan, (void*)&pkt);

	EMACDBG("qmp mbox_send_message ret = %d \n", ret);

	if (ret < 0) {
		EMACERR("Disabling c-tile power collapse failed\n");
		return ret;
	}

	EMACDBG("Disabling c-tile power collapse succeeded");

	return 0;
}

/**
 *  DWC_ETH_QOS_qmp_mailbox_work - Scheduled from probe
 *  @work: work_struct
 */
void DWC_ETH_QOS_qmp_mailbox_work(struct work_struct *work)
{
	struct DWC_ETH_QOS_prv_data *pdata =
		container_of(work, struct DWC_ETH_QOS_prv_data, qmp_mailbox_work);

	EMACDBG("Enter\n");

	/* Send QMP message to disable c-tile power collapse */
	DWC_ETH_QOS_qmp_mailbox_send_message(pdata);

	if (pdata->qmp_mbox_client){
		devm_kfree(&pdata->pdev->dev, pdata->qmp_mbox_client);
		pdata->qmp_mbox_client = NULL;
	}

	if (pdata->qmp_mbox_chan) {
		mbox_free_channel(pdata->qmp_mbox_chan);
		pdata->qmp_mbox_chan = NULL;
	}

	EMACDBG("Exit\n");
}


int DWC_ETH_QOS_enable_ptp_clk(struct device *dev)
{
	int ret;
	const char* ptp_clock_name;

        ret = of_property_read_string_index(dev->of_node, "clock-names", DWC_ETH_QOS_PTP_CLK_INDEX, &ptp_clock_name);

        if (ret){
           EMACERR("unable get ptp clk name\n");
           return ret;
        }

	/* valid value of dwc_eth_qos_res_data.ptp_clk indicates that clock is enabled */
	if (!dwc_eth_qos_res_data.ptp_clk) {

		dwc_eth_qos_res_data.ptp_clk = devm_clk_get(dev, ptp_clock_name);

		if (IS_ERR(dwc_eth_qos_res_data.ptp_clk)) {
			dwc_eth_qos_res_data.ptp_clk = NULL;
			if (dwc_eth_qos_res_data.ptp_clk != ERR_PTR(-EPROBE_DEFER)) {
				EMACERR("unable to get %s\n", ptp_clock_name);
				return -EIO;
			}
		}

		ret = clk_prepare_enable(dwc_eth_qos_res_data.ptp_clk);

		if (ret) {
			EMACERR("Failed to enable %s\n", ptp_clock_name);
			goto ptp_clk_fail;
		}

		ret = clk_set_rate(dwc_eth_qos_res_data.ptp_clk, DWC_ETH_QOS_SYSCLOCK);

		if (ret) {
			EMACERR("Failed to set rate for %s\n", ptp_clock_name);
			goto ptp_clk_fail;
		}
	}

	return 0;

ptp_clk_fail:

	DWC_ETH_QOS_disable_ptp_clk(dev);
	return ret;
}

void DWC_ETH_QOS_disable_ptp_clk(struct device* dev)
{
	if (dwc_eth_qos_res_data.ptp_clk){
		clk_set_rate(dwc_eth_qos_res_data.ptp_clk, 0);
		clk_disable_unprepare(dwc_eth_qos_res_data.ptp_clk);
		devm_clk_put(dev, dwc_eth_qos_res_data.ptp_clk);
	}

	dwc_eth_qos_res_data.ptp_clk = NULL;
}

void DWC_ETH_QOS_resume_clks(struct DWC_ETH_QOS_prv_data *pdata)
{
	EMACDBG("Enter\n");

	if (dwc_eth_qos_res_data.axi_clk)
		clk_prepare_enable(dwc_eth_qos_res_data.axi_clk);

	if (dwc_eth_qos_res_data.ahb_clk)
		clk_prepare_enable(dwc_eth_qos_res_data.ahb_clk);

	if (dwc_eth_qos_res_data.rgmii_clk)
		clk_prepare_enable(dwc_eth_qos_res_data.rgmii_clk);

	if (DWC_ETH_QOS_is_phy_link_up(pdata))
		DWC_ETH_QOS_set_clk_and_bus_config(pdata, pdata->speed);
	else
		DWC_ETH_QOS_set_clk_and_bus_config(pdata, SPEED_10);

#ifdef DWC_ETH_QOS_CONFIG_PTP
	if (dwc_eth_qos_res_data.ptp_clk)
		clk_prepare_enable(dwc_eth_qos_res_data.ptp_clk);
#endif

	pdata->clks_suspended = 0;

	if (pdata->phy_intr_en)
		complete_all(&pdata->clk_enable_done);

	EMACDBG("Exit\n");
}

void DWC_ETH_QOS_suspend_clks(struct DWC_ETH_QOS_prv_data *pdata)
{
	EMACDBG("Enter\n");

	if (pdata->phy_intr_en)
		reinit_completion(&pdata->clk_enable_done);

	pdata->clks_suspended = 1;

	DWC_ETH_QOS_set_clk_and_bus_config(pdata, 0);

	if (dwc_eth_qos_res_data.axi_clk)
		clk_disable_unprepare(dwc_eth_qos_res_data.axi_clk);

	if (dwc_eth_qos_res_data.ahb_clk)
		clk_disable_unprepare(dwc_eth_qos_res_data.ahb_clk);

	if (dwc_eth_qos_res_data.rgmii_clk)
		clk_disable_unprepare(dwc_eth_qos_res_data.rgmii_clk);

#ifdef DWC_ETH_QOS_CONFIG_PTP
	if (dwc_eth_qos_res_data.ptp_clk)
		clk_disable_unprepare(dwc_eth_qos_res_data.ptp_clk);
#endif

	EMACDBG("Exit\n");
}

void DWC_ETH_QOS_disable_clks(struct device* dev)
{
	if (dwc_eth_qos_res_data.axi_clk){
		clk_disable_unprepare(dwc_eth_qos_res_data.axi_clk);
		devm_clk_put(dev, dwc_eth_qos_res_data.axi_clk);
	}

	dwc_eth_qos_res_data.axi_clk = NULL;

	if (dwc_eth_qos_res_data.ahb_clk){
		clk_disable_unprepare(dwc_eth_qos_res_data.ahb_clk);
		devm_clk_put(dev, dwc_eth_qos_res_data.ahb_clk);
	}

	dwc_eth_qos_res_data.ahb_clk = NULL;

	if (dwc_eth_qos_res_data.rgmii_clk){
		clk_disable_unprepare(dwc_eth_qos_res_data.rgmii_clk);
		devm_clk_put(dev, dwc_eth_qos_res_data.rgmii_clk);
	}

	dwc_eth_qos_res_data.rgmii_clk = NULL;

}

static int DWC_ETH_QOS_get_clks(struct device *dev)
{
	int ret = 0;
	const char* axi_clock_name;
	const char* ahb_clock_name;
	const char* rgmii_clock_name;
	dwc_eth_qos_res_data.axi_clk = NULL;
	dwc_eth_qos_res_data.ahb_clk = NULL;
	dwc_eth_qos_res_data.rgmii_clk = NULL;
	dwc_eth_qos_res_data.ptp_clk = NULL;

        ret = of_property_read_string_index(dev->of_node, "clock-names", DWC_ETH_QOS_AXI_CLK_INDEX, &axi_clock_name);

        if (ret){
           EMACERR("unable get axi clk name\n");
           return ret;
        }

        ret = of_property_read_string_index(dev->of_node, "clock-names", DWC_ETH_QOS_SLAVE_AHB_CLK_INDEX, &ahb_clock_name);

        if (ret){
           EMACERR("unable get ahb clk name\n");
           return ret;
        }

        ret = of_property_read_string_index(dev->of_node, "clock-names", DWC_ETH_QOS_RGMII_CLK_INDEX, &rgmii_clock_name);

        if (ret){
           EMACERR("unable get rgmii clk name\n");
           return ret;
        }

	dwc_eth_qos_res_data.axi_clk = devm_clk_get(dev, axi_clock_name);
	if (IS_ERR(dwc_eth_qos_res_data.axi_clk)) {
		if (dwc_eth_qos_res_data.axi_clk != ERR_PTR(-EPROBE_DEFER)) {
			EMACERR("unable to get axi clk\n");
			return -EIO;
		}
	}

	dwc_eth_qos_res_data.ahb_clk = devm_clk_get(dev, ahb_clock_name);
	if (IS_ERR(dwc_eth_qos_res_data.ahb_clk)) {
		if (dwc_eth_qos_res_data.ahb_clk != ERR_PTR(-EPROBE_DEFER)) {
			EMACERR("unable to get ahb clk\n");
			return -EIO;
		}
	}

	dwc_eth_qos_res_data.rgmii_clk = devm_clk_get(dev, rgmii_clock_name);
	if (IS_ERR(dwc_eth_qos_res_data.rgmii_clk)) {
		if (dwc_eth_qos_res_data.rgmii_clk != ERR_PTR(-EPROBE_DEFER)) {
			EMACERR("unable to get rgmii clk\n");
			return -EIO;
		}
	}

	ret = clk_prepare_enable(dwc_eth_qos_res_data.axi_clk);

	if (ret) {
		EMACERR("Failed to enable axi_clk\n");
		goto fail_clk;
	}

	ret = clk_prepare_enable(dwc_eth_qos_res_data.ahb_clk);

	if (ret) {
		EMACERR("Failed to enable ahb_clk\n");
		goto fail_clk;
	}

	ret = clk_prepare_enable(dwc_eth_qos_res_data.rgmii_clk);

	if (ret) {
		EMACERR("Failed to enable rgmii_clk\n");
		goto fail_clk;
	}

	return ret;

fail_clk:
	DWC_ETH_QOS_disable_clks(dev);
	return ret;
}

static int DWC_ETH_QOS_init_panic_notifier(struct DWC_ETH_QOS_prv_data *pdata)
{
	u32 size_iomacro_regs;
	int ret = 1;

	if (gDWC_ETH_QOS_prv_data) {

		size_iomacro_regs =
		DWC_ETH_QOS_rgmii_io_macro_num_of_regs(gDWC_ETH_QOS_prv_data->emac_hw_version_type) * 4;

		gDWC_ETH_QOS_prv_data->emac_reg_base_address =
			(unsigned int *)kzalloc(dwc_eth_qos_res_data.emac_mem_size,GFP_KERNEL);

		if (!gDWC_ETH_QOS_prv_data->emac_reg_base_address)
			ret = 0;

		if (size_iomacro_regs > 0) {
			gDWC_ETH_QOS_prv_data->rgmii_reg_base_address =
				(unsigned int *)kzalloc(size_iomacro_regs, GFP_KERNEL);
		}

		if (!(gDWC_ETH_QOS_prv_data->rgmii_reg_base_address))
			ret = 0;
	}

	return ret;
}

static int DWC_ETH_QOS_panic_notifier(struct notifier_block *this,
		unsigned long event, void *ptr)
{
	u32 size_iomacro_regs;
	int reg_val;

	if (gDWC_ETH_QOS_prv_data) {
		size_iomacro_regs = DWC_ETH_QOS_rgmii_io_macro_num_of_regs(gDWC_ETH_QOS_prv_data->emac_hw_version_type)*4;

                EMACINFO("gDWC_ETH_QOS_prv_data 0x%px\n", gDWC_ETH_QOS_prv_data);
		DWC_ETH_QOS_ipa_stats_read(gDWC_ETH_QOS_prv_data);
		DWC_ETH_QOS_dma_desc_stats_read(gDWC_ETH_QOS_prv_data);

		gDWC_ETH_QOS_prv_data->iommu_domain = emac_emb_smmu_ctx.iommu_domain;
		EMACINFO("emac iommu domain 0x%px\n", gDWC_ETH_QOS_prv_data->iommu_domain);

		EMACINFO("emac register mem 0x%px\n", gDWC_ETH_QOS_prv_data->emac_reg_base_address);
		if (gDWC_ETH_QOS_prv_data->emac_reg_base_address != NULL)
			memcpy(gDWC_ETH_QOS_prv_data->emac_reg_base_address, dwc_eth_qos_base_addr,
				dwc_eth_qos_res_data.emac_mem_size);

		if(size_iomacro_regs > 0) {
			EMACINFO("rgmii register mem 0x%px\n", gDWC_ETH_QOS_prv_data->rgmii_reg_base_address);
			if (gDWC_ETH_QOS_prv_data->rgmii_reg_base_address != NULL)
				memcpy(gDWC_ETH_QOS_prv_data->rgmii_reg_base_address, dwc_rgmii_io_csr_base_addr,
					size_iomacro_regs);
		}

		DMA_CHTDR_CURTDESAPTR_UDFRD(0, reg_val);
		EMACERR("EMAC_DMA_CH0_CURRENT_APP_TXDESC = %#x\n", reg_val);
		DMA_CHRDR_CURRDESAPTR_UDFRD(0, reg_val);
		EMACERR("EMAC_DMA_CH0_CURRENT_APP_RXDESC = %#x\n", reg_val);
		DMA_CHTBAR_CURTBUFAPTR_UDFRD(0, reg_val);
		EMACERR("EMAC_DMA_CH0_CURRENT_APP_TXBUFFER = %#x\n", reg_val);
		DMA_CHRBAR_CURRBUFAPTR_UDFRD(0, reg_val);
		EMACERR("EMAC_DMA_CH0_CURRENT_APP_RXBUFFER = %#x\n", reg_val);
		DMA_CHTDR_CURTDESAPTR_UDFRD(1, reg_val);
                EMACERR("EMAC_DMA_CH1_CURRENT_APP_TXDESC = %#x\n", reg_val);
                DMA_CHRDR_CURRDESAPTR_UDFRD(1, reg_val);
                EMACERR("EMAC_DMA_CH1_CURRENT_APP_RXDESC = %#x\n", reg_val);
                DMA_CHTBAR_CURTBUFAPTR_UDFRD(1, reg_val);
                EMACERR("EMAC_DMA_CH1_CURRENT_APP_TXBUFFER = %#x\n", reg_val);
                DMA_CHRBAR_CURRBUFAPTR_UDFRD(1, reg_val);
                EMACERR("EMAC_DMA_CH1_CURRENT_APP_RXBUFFER = %#x\n", reg_val);

	}
	return NOTIFY_DONE;
}

static struct notifier_block DWC_ETH_QOS_panic_blk = {
	.notifier_call  = DWC_ETH_QOS_panic_notifier,
};

static void DWC_ETH_QOS_disable_regulators(void)
{
	if (dwc_eth_qos_res_data.reg_rgmii) {
		regulator_disable(dwc_eth_qos_res_data.reg_rgmii);
		devm_regulator_put(dwc_eth_qos_res_data.reg_rgmii);
		dwc_eth_qos_res_data.reg_rgmii = NULL;
	}

	if(!dwc_eth_qos_res_data.ext_phy) {
		if (dwc_eth_qos_res_data.reg_emac_phy) {
			regulator_disable(dwc_eth_qos_res_data.reg_emac_phy);
			devm_regulator_put(dwc_eth_qos_res_data.reg_emac_phy);
			dwc_eth_qos_res_data.reg_emac_phy = NULL;
		}
	}
	if (dwc_eth_qos_res_data.reg_rgmii_io_pads) {
		regulator_disable(dwc_eth_qos_res_data.reg_rgmii_io_pads);
		devm_regulator_put(dwc_eth_qos_res_data.reg_rgmii_io_pads);
		dwc_eth_qos_res_data.reg_rgmii_io_pads = NULL;
	}

	if (dwc_eth_qos_res_data.gdsc_emac) {
		regulator_disable(dwc_eth_qos_res_data.gdsc_emac);
		devm_regulator_put(dwc_eth_qos_res_data.gdsc_emac);
		dwc_eth_qos_res_data.gdsc_emac = NULL;
	}
}

static int DWC_ETH_QOS_init_regulators(struct device *dev)
{
	int ret = 0;

	if (of_property_read_bool(dev->of_node, "gdsc_emac-supply")) {
		dwc_eth_qos_res_data.gdsc_emac =
			devm_regulator_get(dev, EMAC_GDSC_EMAC_NAME);
		if (IS_ERR(dwc_eth_qos_res_data.gdsc_emac)) {
			EMACERR("Can not get <%s>\n", EMAC_GDSC_EMAC_NAME);
			ret = PTR_ERR(dwc_eth_qos_res_data.gdsc_emac);
                        goto reg_error;
		}

		ret = regulator_enable(dwc_eth_qos_res_data.gdsc_emac);
		if (ret) {
			EMACERR("Can not enable <%s>\n", EMAC_GDSC_EMAC_NAME);
			goto reg_error;
		}
		EMACDBG("Enabled <%s>\n", EMAC_GDSC_EMAC_NAME);
	}

	if(!dwc_eth_qos_res_data.ext_phy) {
		if (of_property_read_bool(dev->of_node, "vreg_emac_phy-supply")) {
			dwc_eth_qos_res_data.reg_emac_phy =
				devm_regulator_get(dev, EMAC_VREG_EMAC_PHY_NAME);
			if (IS_ERR(dwc_eth_qos_res_data.reg_emac_phy)) {
				EMACERR("Cannot get <%s>\n", EMAC_VREG_EMAC_PHY_NAME);
				ret = PTR_ERR(dwc_eth_qos_res_data.reg_emac_phy);
				goto reg_error;
			}
			if (dwc_eth_qos_res_data.phyad_change) {
				/* Specific load needs to be voted for vreg_emac_phy-supply in this case*/
				ret = regulator_set_load(dwc_eth_qos_res_data.reg_emac_phy, 1000);
				if (ret < 0) {
					EMACERR("Unable to set HPM of vreg_emac_phy:%d\n", ret);
					goto reg_error;
				}
				/* Specific voltage needs to be voted for vreg_emac_phy-supply in this case*/
				ret = regulator_set_voltage(dwc_eth_qos_res_data.reg_emac_phy, 3075000,
									3200000);
				if (ret) {
					EMACERR("Unable to set voltage for vreg_emac_phy:%d\n", ret);
					goto reg_error;
				}
			}
			ret = regulator_enable(dwc_eth_qos_res_data.reg_emac_phy);
			if (ret) {
				EMACERR("Can not enable <%s>\n", EMAC_VREG_EMAC_PHY_NAME);
				goto reg_error;
			}
			EMACDBG("Enabled <%s>\n",EMAC_VREG_EMAC_PHY_NAME );
		}
	}
	if (of_property_read_bool(dev->of_node, "vreg_rgmii_io_pads-supply")) {
		dwc_eth_qos_res_data.reg_rgmii_io_pads =
			devm_regulator_get(dev, EMAC_VREG_RGMII_IO_PADS_NAME);
		if (IS_ERR(dwc_eth_qos_res_data.reg_rgmii_io_pads)) {
			EMACERR("Cannot get <%s>\n", EMAC_VREG_RGMII_IO_PADS_NAME);
			ret = PTR_ERR(dwc_eth_qos_res_data.reg_rgmii_io_pads);
                        goto reg_error;
		}
		ret = regulator_enable(dwc_eth_qos_res_data.reg_rgmii_io_pads);
		if (ret) {
			EMACERR("Can not enable <%s>\n", EMAC_VREG_RGMII_IO_PADS_NAME);
			goto reg_error;
		}
		/* Reading current voltage for fixed regulators from PMIC is not possible,
		 * Use regulator_get_voltage to read minV value set in device tree node.
		 */
		dwc_eth_qos_res_data.reg_rgmii_io_pads_voltage =
		   regulator_get_voltage(dwc_eth_qos_res_data.reg_rgmii_io_pads);
		if (dwc_eth_qos_res_data.reg_rgmii_io_pads_voltage < 0) {
			EMACERR("Can not read voltage for <%s>\n", EMAC_VREG_RGMII_IO_PADS_NAME);
			goto reg_error;
		}
	}

	/* Enable vreg_rgmii-supply only if vreg_rgmii_io_pads-supply is in 2.5V mode */
	if (of_property_read_bool(dev->of_node, "vreg_rgmii-supply")
	    && (dwc_eth_qos_res_data.reg_rgmii_io_pads_voltage == 2500000)) {
		dwc_eth_qos_res_data.reg_rgmii =
			devm_regulator_get(dev, EMAC_VREG_RGMII_NAME);
		if (IS_ERR(dwc_eth_qos_res_data.reg_rgmii)) {
			EMACERR("Can not get <%s>\n", EMAC_VREG_RGMII_NAME);
			ret = PTR_ERR(dwc_eth_qos_res_data.reg_rgmii);
                        goto reg_error;
		}
		ret = regulator_enable(dwc_eth_qos_res_data.reg_rgmii);
		if (ret) {
			EMACERR("Cannot enable <%s>\n", EMAC_VREG_RGMII_NAME);
			goto reg_error;
		}
	}

	return ret;

reg_error:
	DWC_ETH_QOS_disable_regulators();
	return ret;
}

void DWC_ETH_QOS_reset_phy_enable_interrupt(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret =  0;
	//reset phy
	if (dwc_eth_qos_res_data.is_gpio_phy_reset &&
	    !dwc_eth_qos_res_data.phyad_change) {
		ret = setup_gpio_output_common(
					&pdata->pdev->dev, EMAC_GPIO_PHY_RESET_NAME,
					&pdata->res_data->gpio_phy_reset, PHY_RESET_GPIO_LOW);
		if (ret) {
			EMACERR("Failed to setup <%s> gpio\n",
				EMAC_GPIO_PHY_RESET_NAME);
			goto gpio_error;
		}
		if (dwc_eth_qos_res_data.phy_reset_delay_msecs[0]) {
			EMACERR("phy Hw pre reset delay in msecs %d\n",dwc_eth_qos_res_data.phy_reset_delay_msecs[0]);
			mdelay(dwc_eth_qos_res_data.phy_reset_delay_msecs[0]);
		}

		gpio_set_value(dwc_eth_qos_res_data.gpio_phy_reset, PHY_RESET_GPIO_HIGH);
		EMACERR("PHY is out of reset successfully\n");

		if (dwc_eth_qos_res_data.phy_reset_delay_msecs[1]) {
			/* Add delay of 50ms so that phy should get sufficient time*/
			EMACERR("phy Hw post reset delay in msecs %d\n",dwc_eth_qos_res_data.phy_reset_delay_msecs[1]);
			mdelay(dwc_eth_qos_res_data.phy_reset_delay_msecs[1]);
		}
	}

	/*Enable phy interrupt*/
	if (pdata->phy_intr_en) {
		pdata->phydev->irq = PHY_IGNORE_INTERRUPT;
		pdata->phydev->interrupts =  PHY_INTERRUPT_ENABLED;
		if (pdata->phydev->drv->config_intr &&
			!pdata->phydev->drv->config_intr(pdata->phydev)){
			DWC_ETH_QOS_request_phy_wol(pdata);
		} else {
			EMACERR("Failed to configure PHY interrupts");
		}
	}
gpio_error:
	DWC_ETH_QOS_free_gpios();
	return ret;
}

int DWC_ETH_QOS_phy_power_on(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = 0;

	if(pdata->res_data->reg_emac_phy) {
		ret = regulator_enable(pdata->res_data->reg_emac_phy);
		if (ret) {
			EMACERR("Can not enable <%s>\n", EMAC_VREG_EMAC_PHY_NAME);
			return ret;
		}
	}
	else {
		EMACERR("reg_emac_phy is NULL\n");
	}
	return ret;
}

void DWC_ETH_QOS_phy_power_off(struct DWC_ETH_QOS_prv_data *pdata)
{
	if(pdata->res_data->reg_emac_phy) {
		if (regulator_is_enabled(pdata->res_data->reg_emac_phy)) {
			regulator_disable(pdata->res_data->reg_emac_phy);
			if (gpio_is_valid(dwc_eth_qos_res_data.gpio_phy_reset))
				gpio_free(dwc_eth_qos_res_data.gpio_phy_reset);
			dwc_eth_qos_res_data.gpio_phy_reset = -1;
		} else {
			EMACERR("reg_emac_phy is NULL\n");
		}
	}
}

static int setup_gpio_input_common
	(struct device *dev, const char *name, int *gpio)
{
	int ret = 0;

	if (of_find_property(dev->of_node, name, NULL)) {
		*gpio = ret = of_get_named_gpio(dev->of_node, name, 0);
		if (ret >= 0) {
			ret = gpio_request(*gpio, name);
			if (ret) {
				EMACERR("%s: Can't get GPIO %s, ret = %d\n",
						 __func__, name, *gpio);
				*gpio = -1;
				return ret;
			}

			ret = gpio_direction_input(*gpio);
			if (ret) {
				EMACERR(
				   "%s: Can't set GPIO %s direction, ret = %d\n",
				   __func__, name, ret);
				return ret;
			}
		} else {
			if (ret == -EPROBE_DEFER)
				EMACERR("get EMAC_GPIO probe defer\n");
			else
				EMACERR("can't get gpio %s ret %d", name, ret);
			return ret;
		}
	} else {
		EMACERR("can't find gpio %s", name);
		ret = -EINVAL;
	}

	return ret;
}

int setup_gpio_output_common
	(struct device *dev, const char *name, int *gpio, int value)
{
	int ret = 0;

	if (of_find_property(dev->of_node, name, NULL)) {
		*gpio = ret = of_get_named_gpio(dev->of_node, name, 0);
		if (ret >= 0) {
			ret = gpio_request(*gpio, name);
			if (ret) {
				EMACERR(
				   "%s: Can't get GPIO %s, ret = %d\n",
				   __func__, name, *gpio);
				*gpio = -1;
				return ret;
			}

			ret = gpio_direction_output(*gpio, value);
			if (ret) {
				EMACERR(
				   "%s: Can't set GPIO %s direction, ret = %d\n",
				   __func__, name, ret);
				return ret;
			}
		} else {
			if (ret == -EPROBE_DEFER)
				EMACERR("get EMAC_GPIO probe defer\n");
			else
				EMACERR("can't get gpio %s ret %d", name, ret);
			return ret;
		}
	} else {
		EMACERR("can't find gpio %s", name);
		ret = -EINVAL;
	}

	return ret;
}

void DWC_ETH_QOS_free_gpios(void)
{
	if (gpio_is_valid(dwc_eth_qos_res_data.gpio_phy_intr_redirect))
		gpio_free(dwc_eth_qos_res_data.gpio_phy_intr_redirect);
	dwc_eth_qos_res_data.gpio_phy_intr_redirect = -1;

	if (gpio_is_valid(dwc_eth_qos_res_data.gpio_phy_reset))
		gpio_free(dwc_eth_qos_res_data.gpio_phy_reset);
	dwc_eth_qos_res_data.gpio_phy_reset = -1;
}

static int DWC_ETH_QOS_init_gpios(struct device *dev)
{
	int ret = 0;

	dwc_eth_qos_res_data.gpio_phy_intr_redirect = -1;
	dwc_eth_qos_res_data.gpio_phy_reset = -1;

	if (dwc_eth_qos_res_data.is_gpio_phy_intr_redirect) {
		ret = setup_gpio_input_common(
			dev, EMAC_GPIO_PHY_INTR_REDIRECT_NAME,
			&dwc_eth_qos_res_data.gpio_phy_intr_redirect);

		if (ret) {
			EMACERR("Failed to setup <%s> gpio\n",
					EMAC_GPIO_PHY_INTR_REDIRECT_NAME);
			goto gpio_error;
		}
	}

	if(!dwc_eth_qos_res_data.ext_phy && !dwc_eth_qos_res_data.mac2mac_en) {
		if (dwc_eth_qos_res_data.is_gpio_phy_reset &&
			!dwc_eth_qos_res_data.phyad_change) {
			ret = setup_gpio_output_common(
				dev, EMAC_GPIO_PHY_RESET_NAME,
				&dwc_eth_qos_res_data.gpio_phy_reset, PHY_RESET_GPIO_LOW);

			if (ret) {
				EMACERR("Failed to setup <%s> gpio\n",
						EMAC_GPIO_PHY_RESET_NAME);
				goto gpio_error;
			}

			if (dwc_eth_qos_res_data.phy_reset_delay_msecs[0]) {
				EMACDBG("phy Hw pre reset delay in msecs %d\n",dwc_eth_qos_res_data.phy_reset_delay_msecs[0]);
				mdelay(dwc_eth_qos_res_data.phy_reset_delay_msecs[0]);
			}

			gpio_set_value(dwc_eth_qos_res_data.gpio_phy_reset, PHY_RESET_GPIO_HIGH);
			EMACDBG("PHY is out of reset successfully\n");

			if (dwc_eth_qos_res_data.phy_reset_delay_msecs[1]) {
				/* Add delay of 50ms so that phy should get sufficient time*/
				EMACDBG("phy Hw post reset delay in msecs %d\n",dwc_eth_qos_res_data.phy_reset_delay_msecs[1]);
				mdelay(dwc_eth_qos_res_data.phy_reset_delay_msecs[1]);
			}
		}
	}
	return ret;

gpio_error:
	DWC_ETH_QOS_free_gpios();
	return ret;
}

static struct of_device_id DWC_ETH_QOS_plat_drv_match[] = {
	{ .compatible = "qcom,emac-dwc-eqos", },
	{ .compatible = "qcom,emac-smmu-embedded", },
	{}
};

void is_ipv6_NW_stack_ready(struct work_struct *work)
{
	struct delayed_work *dwork;
	struct DWC_ETH_QOS_prv_data *pdata;
	int ret;

	EMACDBG("\n");
	dwork = container_of(work, struct delayed_work, work);
	pdata = container_of(dwork, struct DWC_ETH_QOS_prv_data, ipv6_addr_assign_wq);

	ret = DWC_ETH_QOS_add_ipv6addr(pdata);
	if (ret)
		return;

	cancel_delayed_work_sync(&pdata->ipv6_addr_assign_wq);
	flush_delayed_work(&pdata->ipv6_addr_assign_wq);
	return;
}

int DWC_ETH_QOS_add_ipv6addr(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = -EFAULT;;
#ifdef DWC_ETH_QOS_BUILTIN
	struct in6_ifreq ir6;
	char* prefix;
	struct ip_params *ip_info = &pparams;
	struct net *net = dev_net(pdata->dev);

	EMACDBG("\n");
	if (!net || !net->genl_sock || !net->genl_sock->sk_socket) {
		EMACERR("Sock is null, unable to assign ipv6 address\n");
		return -EFAULT;
	}

	if (!net->ipv6.devconf_dflt) {
		EMACDBG("ipv6.devconf_dflt is null, schedule wq\n");
		schedule_delayed_work(&pdata->ipv6_addr_assign_wq, msecs_to_jiffies(1000));
		return ret;
	}

	/*For valid IPv6 address*/
	memset(&ir6, 0, sizeof(ir6));
	memcpy(&ir6, &ip_info->ipv6_addr, sizeof(struct in6_ifreq));
	ir6.ifr6_ifindex = pdata->dev->ifindex;

	if ((prefix = strchr(ip_info->ipv6_addr_str, '/')) == NULL)
		ir6.ifr6_prefixlen = 0;
	else {
		ir6.ifr6_prefixlen = simple_strtoul(prefix + 1, NULL, 0);
		if (ir6.ifr6_prefixlen > 128)
			ir6.ifr6_prefixlen = 0;
	}

	ret = inet6_ioctl(net->genl_sock->sk_socket, SIOCSIFADDR, (unsigned long)(void *)&ir6);
	if (ret)
		EMACERR("Can't setup IPv6 address!\r\n");
	else {
#if defined(DWC_ETH_QOS_BUILTIN) && defined(CONFIG_MSM_BOOT_TIME_MARKER)
		place_marker("M - Ethernet Assigned IPv6 address");
#endif
		EMACKPI("M - Ethernet Assigned IPv6 address");
	}
#endif
	return ret;
}

int DWC_ETH_QOS_add_ipaddr(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret=0;
#ifdef DWC_ETH_QOS_BUILTIN
	struct ip_params *ip_info = &pparams;
	struct ifreq ir;
	struct sockaddr_in *sin = (void *) &ir.ifr_ifru.ifru_addr;
	struct net *net = dev_net(pdata->dev);

	if (!net || !net->genl_sock || !net->genl_sock->sk_socket) {
		EMACERR("Sock is null, unable to assign ipv4 address\n");
		return -EFAULT;
	}

	/*For valid Ipv4 address*/
	memset(&ir, 0, sizeof(ir));
	memcpy(&sin->sin_addr.s_addr, &ip_info->ipv4_addr,
		   sizeof(sin->sin_addr.s_addr));
	strcpy(ir.ifr_ifrn.ifrn_name, pdata->dev->name);
	sin->sin_family = AF_INET;
	sin->sin_port = 0;

	ret = inet_ioctl(net->genl_sock->sk_socket, SIOCSIFADDR, (unsigned long)(void *)&ir);
	if (ret)
		EMACERR( "Can't setup IPv4 address!: %d\r\n", ret);
	else {
#if defined(DWC_ETH_QOS_BUILTIN) && defined(CONFIG_MSM_BOOT_TIME_MARKER)
		place_marker("M - Etherent Assigned IPv4 address");
#endif
		EMACKPI("M - Etherent Assigned IPv4 address");
	}
#endif
	return ret;
}

/*!
 * \brief Parse the config file to obtain the MAC address
 *
 * \param[in] None
 *
 * \return None
 *
 */

static void DWC_ETH_QOS_read_mac_addr_from_config(void)
{
	int ret = -ENOENT;
	void *data = NULL;
	char *file_path = MAC_ADDR_CFG_FPATH;
	loff_t size = 0;
	loff_t max_size = 30;

	EMACDBG("Enter\n");

	ret = kernel_read_file_from_path(file_path, &data, &size,
				max_size, READING_POLICY);

	if (ret < 0) {
		EMACINFO("unable to open file: %s (%d)\n", file_path, ret);
		goto ret;
	}

	if (!mac_pton(data, config_dev_addr) && !is_valid_ether_addr(config_dev_addr)) {
		EMACERR("Invalid mac addr found in emac_config.ini\n");
		goto ret;
	}

	EMACDBG("mac address read from config.ini successfully\n");
	ether_addr_copy(dev_addr, config_dev_addr);

ret:
	if (data)
		vfree(data);
	return;
}

static unsigned int DWC_ETH_QOS_poll_rec_dev_emac(struct file *file,
						poll_table *wait)
{
	int mask = 0;

	EMACDBG("\n");

	poll_wait(file, &mac_rec_wq, wait);

	if (mac_rec_wq_flag) {
		mask = POLLIN | POLLRDNORM;
		mac_rec_wq_flag = false;
	}

	EMACDBG("mask %d\n", mask);

	return mask;
}

static ssize_t DWC_ETH_QOS_mac_recovery_enable(struct file *file,
					const char __user *user_buf,
					size_t count, loff_t *ppos)
{
	unsigned char in_buf[15] = {0};
	int i, ret;

	if (!gDWC_ETH_QOS_prv_data) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	if (sizeof(in_buf) < count) {
		EMACERR("emac string is too long - count=%u\n", count);
		return -EFAULT;
	}

	memset(in_buf, 0,  sizeof(in_buf));
	ret = copy_from_user(in_buf, user_buf, count);

	for (i = 0; i < MAC_ERR_CNT; i++) {
		if (in_buf[i] == '1')
			gDWC_ETH_QOS_prv_data->mac_rec_en[i] = true;
		else
			gDWC_ETH_QOS_prv_data->mac_rec_en[i] = false;
	}
	return count;
}


static ssize_t DWC_ETH_QOS_read_rec_dev_emac(struct file *file, char __user *usr_buf,
					size_t count, loff_t *f_pos)
{
	char *buf;
	unsigned int len = 0, buf_len = 6000;
	ssize_t ret_cnt;


	if (!gDWC_ETH_QOS_prv_data) {
		EMACERR(" %s NULL Pointer \n",__func__);
		return -EINVAL;
	}

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_RW_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[PHY_RW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_DET_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[PHY_DET_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"CRC_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[CRC_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RECEIVE_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[RECEIVE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"OVERFLOW_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[OVERFLOW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"FBE_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[FBE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RBU_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[RBU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"TDU_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[TDU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"DRIBBLE_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[DRIBBLE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"WDT_ERR", gDWC_ETH_QOS_prv_data->mac_err_cnt[WDT_ERR]);

	len += scnprintf(buf + len, buf_len - len, "\n\n%s  =  %d\n",
			"PHY_RW_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[PHY_RW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_DET_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[PHY_DET_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"CRC_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[CRC_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RECEIVE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[RECEIVE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"OVERFLOW_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[OVERFLOW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"FBE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[FBE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RBU_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[RBU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"TDU_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[TDU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"DRIBBLE_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[DRIBBLE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"WDT_rec", gDWC_ETH_QOS_prv_data->mac_rec_en[WDT_ERR]);

	len += scnprintf(buf + len, buf_len - len, "\n\n%s  =  %d\n",
			"PHY_RW_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[PHY_RW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"PHY_DET_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[PHY_DET_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"CRC_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[CRC_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RECEIVE_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[RECEIVE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"OVERFLOW_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[OVERFLOW_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"FBE_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[FBE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"RBU_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[RBU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"TDU_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[TDU_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"DRIBBLE_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[DRIBBLE_ERR]);
	len += scnprintf(buf + len, buf_len - len, "%s  =  %d\n",
			"WDT_ERR", gDWC_ETH_QOS_prv_data->mac_rec_cnt[WDT_ERR]);

	if (len > buf_len)
		len = buf_len;

	EMACDBG("%s", buf);
	ret_cnt = simple_read_from_buffer(usr_buf, count, f_pos, buf, len);
	kfree(buf);
	return ret_cnt;
}

static const struct file_operations emac_rec_fops = {
	.owner = THIS_MODULE,
	.open = simple_open,
	.read = DWC_ETH_QOS_read_rec_dev_emac,
	.write = DWC_ETH_QOS_mac_recovery_enable,
	.poll = DWC_ETH_QOS_poll_rec_dev_emac,
};

static void DWC_ETH_QOS_remove_emac_rec_device_node(struct DWC_ETH_QOS_prv_data *pdata)
{
	device_destroy(pdata->emac_rec_class, pdata->emac_rec_dev_t);
	class_destroy(pdata->emac_rec_class);
	cdev_del(pdata->emac_rec_cdev);
	unregister_chrdev_region(pdata->emac_rec_dev_t, 1);
}


static int DWC_ETH_QOS_create_emac_rec_device_node(dev_t *emac_dev_t,
						struct cdev **emac_cdev,
						struct class **emac_class,
						char *emac_dev_node_name)
{
	int ret;

	ret = alloc_chrdev_region(emac_dev_t, 0, 1,
							  emac_dev_node_name);
	if (ret) {
		EMACERR("alloc_chrdev_region error for node %s\n",
				emac_dev_node_name);
		goto alloc_chrdev1_region_fail;
	}

	*emac_cdev = cdev_alloc();
	if (!*emac_cdev) {
		ret = -ENOMEM;
		EMACERR("failed to alloc cdev\n");
		goto fail_alloc_cdev;
	}
	cdev_init(*emac_cdev, &emac_rec_fops);

	ret = cdev_add(*emac_cdev, *emac_dev_t, 1);
	if (ret < 0) {
		EMACERR(":cdev_add err=%d\n", -ret);
		goto cdev1_add_fail;
	}

	*emac_class = class_create(THIS_MODULE, emac_dev_node_name);
	if (!*emac_class) {
		ret = -ENODEV;
		EMACERR("failed to create class\n");
		goto fail_create_class;
	}

	if (!device_create(*emac_class, NULL,
						*emac_dev_t, NULL, emac_dev_node_name)) {
		ret = -EINVAL;
		EMACERR("failed to create device_create\n");
		goto fail_create_device;
	}

	EMACERR(" mac recovery node opened");
	return 0;

fail_create_device:
	class_destroy(*emac_class);
fail_create_class:
	cdev_del(*emac_cdev);
cdev1_add_fail:
fail_alloc_cdev:
	unregister_chrdev_region(*emac_dev_t, 1);
alloc_chrdev1_region_fail:
	return ret;
}

static int DWC_ETH_QOS_reset_phy(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = 0;
	if (pdata->phy_intr_en) {
		pdata->phydev->irq = PHY_IGNORE_INTERRUPT;
		pdata->phydev->interrupts =  PHY_INTERRUPT_ENABLED;

		if (pdata->phydev->drv->config_intr &&
			!pdata->phydev->drv->config_intr(pdata->phydev)){
			DWC_ETH_QOS_request_phy_wol(pdata);
		} else {
			EMACERR("Failed to configure PHY interrupts");
			BUG();
		}
	}
}

static int DWC_ETH_QOS_writeback_desc_rec(struct DWC_ETH_QOS_prv_data *pdata, int chan)
{
	return -EOPNOTSUPP;
}

static int DWC_ETH_QOS_reset_phy_rec(struct  DWC_ETH_QOS_prv_data *pdata, int int_en)
{
	int ret = 1;
	int backup_autoneg, read_status;
	u32 backup_bmcr;

	if (int_en && (pdata->phydev &&
		pdata->phydev->autoneg == AUTONEG_DISABLE)) {
		backup_autoneg = pdata->phydev->autoneg;
		read_status = DWC_ETH_QOS_mdio_read_direct(pdata,
							pdata->phyaddr,
							MII_BMCR, &backup_bmcr);
	} else {
			backup_autoneg = AUTONEG_ENABLE;
	}

	DWC_ETH_QOS_phy_power_off(pdata);

	DWC_ETH_QOS_phy_power_on(pdata);

	if (int_en) {
		DWC_ETH_QOS_reset_phy(pdata);
		if (backup_autoneg == AUTONEG_DISABLE && pdata->phydev) {
			pdata->phydev->autoneg = backup_autoneg;
			phy_write(pdata->phydev, MII_BMCR, backup_bmcr);
		}
	}
	return ret;
}

static int DWC_ETH_QOS_tx_clean_rec(struct DWC_ETH_QOS_prv_data *pdata, int chan)
{
	int ret = 1;

	if(!(pdata->ipa_enabled && chan == IPA_DMA_TX_CH)) {
		DWC_ETH_QOS_tx_interrupt(pdata->dev, pdata, chan);
	}

	return ret;
}

static int DWC_ETH_QOS_reset_tx_dma_rec(struct DWC_ETH_QOS_prv_data *pdata, int chan)
{
	int ret = 1;
	struct desc_if_struct *desc_if = &pdata->desc_if;
	struct hw_if_struct *hw_if = &pdata->hw_if;

	if((pdata->ipa_enabled && chan == IPA_DMA_TX_CH)) {
		return;
	}

	netif_stop_subqueue(pdata->dev, chan);

	/* stop DMA TX */
	hw_if->stop_dma_tx(chan);

	/* free tx skb's */
	desc_if->tx_skb_free_mem_single_q(pdata, chan);

	/* reinit Tx descriptor */
	desc_if->wrapper_tx_desc_init_single_q(pdata, chan);

	/* start DMA TX */
	hw_if->start_dma_tx(chan);
	netif_wake_subqueue(pdata->dev, chan);
	return ret;

}

static int DWC_ETH_QOS_schedule_poll(struct DWC_ETH_QOS_prv_data *pdata, int chan)
{
	struct DWC_ETH_QOS_rx_queue *rx_q = &pdata->rx_queue[chan];
	int ret = 1;

	if(!(pdata->ipa_enabled && chan == IPA_DMA_RX_CH))
		if (likely(napi_schedule_prep(&rx_q->napi))) {
			DWC_ETH_QOS_disable_all_ch_rx_interrpt(pdata);
			__napi_schedule(&rx_q->napi);
		}
	return ret;
}

static void DWC_ETH_QOS_tdu_rec_wq(struct work_struct *work)
{
	struct delayed_work *dwork;

	int ret;

	dwork = container_of(work, struct delayed_work, work);

	struct DWC_ETH_QOS_prv_data *pdata;

	pdata = container_of(dwork, struct DWC_ETH_QOS_prv_data, tdu_rec);

	if (!pdata)
		return;

	ret = DWC_ETH_QOS_tx_clean_rec(pdata, pdata->tdu_chan);

	if (!ret)
		return;

	pdata->tdu_scheduled = false;
}

int DWC_ETH_QOS_handle_mac_err(struct DWC_ETH_QOS_prv_data *pdata, int type, int chan)
{
	int ret = 1;

	if (!pdata)
		return -EINVAL;

	pdata->mac_err_cnt[type]++;

	if (pdata->mac_rec_en[type]) {
		if (pdata->mac_rec_cnt[type] >
			pdata->mac_rec_threshold[type]) {
			EMACERR("exceeded recovery threshold for %s",
					err_names[type]);
			pdata->mac_rec_en[type] = false;
			ret = 0;
		} else {
		pdata->mac_rec_cnt[type]++;
		switch (type) {
		case PHY_RW_ERR:
		{
			if(dwc_eth_qos_res_data.mac2mac_en) {
				EMACERR("%s: %s: PHY is not registered\n",
					__func__, pdata->dev->name);
				return -ENODEV;
			}

			ret = DWC_ETH_QOS_reset_phy_rec(pdata, true);
			if (!ret) {
				EMACERR("recovery failed for %s",
						err_names[type]);
				pdata->mac_rec_fail[type] = true;
			}
		}
		break;
		case PHY_DET_ERR:
		{
			if(dwc_eth_qos_res_data.mac2mac_en) {
				EMACERR("%s: %s: PHY is not registered\n",
					__func__, pdata->dev->name);
				return -ENODEV;
			}

			ret = DWC_ETH_QOS_reset_phy_rec(pdata, false);
			if (!ret) {
				EMACERR("recovery failed for %s",
						err_names[type]);
				pdata->mac_rec_fail[type] = true;
			}
		}
		break;
		case FBE_ERR:
		{
			ret = DWC_ETH_QOS_reset_tx_dma_rec(pdata, chan);
			if (!ret) {
				EMACERR("recovery failed for %s",
						err_names[type]);
				pdata->mac_rec_fail[type] = true;
			}
		}
			break;
			case RBU_ERR:
			{
				ret = DWC_ETH_QOS_schedule_poll(pdata, chan);
				if (!ret) {
					EMACERR("recovery failed for %s",
							err_names[type]);
					pdata->mac_rec_fail[type] = true;
				}
			}
			break;
			case TDU_ERR:
			{
				if (!pdata->tdu_scheduled) {
					pdata->tdu_chan = chan;
					schedule_delayed_work
					(&pdata->tdu_rec,
					 msecs_to_jiffies(3000));
					pdata->tdu_scheduled = true;
				}
			}
			break;
			case CRC_ERR:
			case RECEIVE_ERR:
			case OVERFLOW_ERR:
			case DRIBBLE_ERR:
			case WDT_ERR:
			{
				ret = DWC_ETH_QOS_writeback_desc_rec(pdata, chan);
				if (!ret) {
					EMACERR("recovery failed for %s",
							err_names[type]);
					pdata->mac_rec_fail[type] = true;
				}
			}
			break;
			default:
			break;
			}
			}
	}
	mac_rec_wq_flag = true;
	wake_up_interruptible(&mac_rec_wq);

	return ret;
}


static void DWC_ETH_QOS_mac_rec_init(struct DWC_ETH_QOS_prv_data *pdata)
{
	int threshold[] = {10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
	int en[] = {0, 1, 0, 0, 0, 0, 0, 0, 0, 0};
	int i;

	for (i = 0; i < MAC_ERR_CNT; i++) {
		pdata->mac_rec_threshold[i] = threshold[i];
		pdata->mac_rec_en[i] = en[i];
		pdata->mac_err_cnt[i] = 0;
		pdata->mac_rec_cnt[i] = 0;
	}
	INIT_DELAYED_WORK(&pdata->tdu_rec,
					DWC_ETH_QOS_tdu_rec_wq);
}

static int DWC_ETH_QOS_alloc_hm_stats(struct health_monitor *hm_stats)
{
	int i, ret = 0;

	hm_stats->cm_hw_stats = kzalloc(sizeof(struct common_hw_stats), GFP_KERNEL);
	if (!hm_stats->cm_hw_stats)
		return -ENOMEM;

	hm_stats->cm_hw_stats->mmc_cnts = kzalloc(sizeof(struct mmc_counters), GFP_KERNEL);
	if (!hm_stats->cm_hw_stats->mmc_cnts) {
		ret = -ENOMEM;
		goto free_cm_hw_stats;
	}

	for (i = 0; i <= DMA_CH1; i++) {
		hm_stats->tx_dma_stats[i] = kzalloc(sizeof(struct dma_stats), GFP_KERNEL);
		if (!hm_stats->tx_dma_stats[i]) {
			ret = -ENOMEM;
			goto free_tx_dma_stats;
		}
	}

	for (i = 0; i <= DMA_CH2; i++) {
		hm_stats->rx_dma_stats[i] = kzalloc(sizeof(struct dma_stats), GFP_KERNEL);
		if (!hm_stats->rx_dma_stats[i]) {
			ret = -ENOMEM;
			goto free_rx_dma_stats;
		}
	}

	hm_stats->sw_path_dvr_stats = kzalloc(sizeof(struct sw_path_driver_stats), GFP_KERNEL);
	if (!hm_stats->sw_path_dvr_stats) {
		ret = -ENOMEM;
		goto free_rx_dma_stats;
	}

	return 0;

free_rx_dma_stats:
	for (i = 0; i <= DMA_CH2; i++) {
		kfree(hm_stats->rx_dma_stats[i]);
		hm_stats->rx_dma_stats[i] = NULL;
	}

free_tx_dma_stats:
	for (i = 0; i <= DMA_CH1; i++) {
		kfree(hm_stats->tx_dma_stats[i]);
		hm_stats->tx_dma_stats[i] = NULL;
	}
	kfree(hm_stats->cm_hw_stats->mmc_cnts);
	hm_stats->cm_hw_stats->mmc_cnts = NULL;

free_cm_hw_stats:
	kfree(hm_stats->cm_hw_stats);
	hm_stats->cm_hw_stats = NULL;

	return ret;
}

static void DWC_ETH_QOS_free_hm_stats(struct health_monitor *hm_stats)
{
	int i;

	if (!hm_stats)
		return;

	if (hm_stats->cm_hw_stats) {
		kfree(hm_stats->cm_hw_stats->mmc_cnts);
		hm_stats->cm_hw_stats->mmc_cnts = NULL;
		kfree(hm_stats->cm_hw_stats);
		hm_stats->cm_hw_stats = NULL;
	}

	for (i = 0; i <= DMA_CH1; i++) {
		kfree(hm_stats->tx_dma_stats[i]);
		hm_stats->tx_dma_stats[i] = NULL;
	}

	for (i = 0; i <= DMA_CH2; i++) {
		kfree(hm_stats->rx_dma_stats[i]);
		hm_stats->rx_dma_stats[i] = NULL;
	}

	kfree(hm_stats->sw_path_dvr_stats);
	hm_stats->sw_path_dvr_stats = NULL;
}

static bool DWC_ETH_QOS_is_dma_pointer_stuck(dma_addr_t old_ptr, dma_addr_t new_ptr)
{
	return (old_ptr == new_ptr);
}

static bool DWC_ETH_QOS_is_mac_counter_stuck(u32 old_cnt, u32 new_cnt)
{
	return (old_cnt == new_cnt);
}

static bool DWC_ETH_QOS_is_sw_counter_stuck(u32 old_pkt_n, u32 new_pkt_n)
{
	return (old_pkt_n == new_pkt_n);
}

static bool DWC_ETH_QOS_is_dma_status_faulty(u32 rps)
{
	return (rps == DMA_RX_STATE_IDLE || rps == DMA_RX_STATE_SUSPENDED);
}

static bool DWC_ETH_QOS_is_rx_channel_pointer_stuck(struct dma_stats *old_rx,
						struct dma_stats *new_rx)
{
	bool cur_stuck = DWC_ETH_QOS_is_dma_pointer_stuck(old_rx->current_pointer,
						      new_rx->current_pointer);
	u32 ring_len = new_rx->ring_length * DMA_DESCRIPTOR_SIZE;
	bool overflow = new_rx->tail_pointer > new_rx->head_pointer + ring_len;
	bool underflow = new_rx->head_pointer > new_rx->current_pointer;

	return (underflow || overflow || cur_stuck);
}

static void DWC_ETH_QOS_reset_mmc_counters(struct DWC_ETH_QOS_prv_data *pdata)
{
	pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb = 0;
	pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb = 0;
	pdata->new_hm_stats->cm_hw_stats->mmc_rx_fifo_overflow = 0;
	pdata->new_hm_stats->cm_hw_stats->iomacro_error = 0;
}

static int DWC_ETH_QOS_reset_dma_channel_stats(struct DWC_ETH_QOS_prv_data *pdata,
					   u32 chan_num, enum direction dir)
{
	if (!pdata || !pdata->new_hm_stats)
		return -EINVAL;

	if (dir == DIRECTION_TX) {
		if (chan_num >= pdata->tx_queue_cnt)
			return -EINVAL;
		if (!pdata->new_hm_stats->tx_dma_stats[chan_num])
			return -EINVAL;
		pdata->new_hm_stats->tx_dma_stats[chan_num]->head_pointer = 0;
		pdata->new_hm_stats->tx_dma_stats[chan_num]->current_pointer = 0;
		pdata->new_hm_stats->tx_dma_stats[chan_num]->tail_pointer = 0;
	} else if (dir == DIRECTION_RX) {
		if (chan_num >= pdata->rx_queue_cnt)
			return -EINVAL;
		if (!pdata->new_hm_stats->rx_dma_stats[chan_num])
			return -EINVAL;
		pdata->new_hm_stats->rx_dma_stats[chan_num]->head_pointer = 0;
		pdata->new_hm_stats->rx_dma_stats[chan_num]->current_pointer = 0;
		pdata->new_hm_stats->rx_dma_stats[chan_num]->tail_pointer = 0;
	} else {
		return -EINVAL;
	}

	return 0;
}

static bool DWC_ETH_QOS_is_mac_hw_stalled(enum stall_status tx_hw,
				      enum stall_status tx_sw,
				      enum stall_status rx_hw,
				      enum stall_status rx_sw)
{
	return (tx_hw == MAC_HW_STALLED || tx_sw == MAC_HW_STALLED ||
		rx_hw == MAC_HW_STALLED || rx_sw == MAC_HW_STALLED);
}

static bool DWC_ETH_QOS_is_hw_path_stalled(enum stall_status tx_hw,
				       enum stall_status rx_hw)
{
	return (tx_hw == TX_HW_PATH_STALLED || rx_hw == RX_HW_PATH_STALLED);
}

static bool DWC_ETH_QOS_is_sw_tx_path_stalled(enum stall_status tx_sw)
{
	return (tx_sw == TX_SW_PATH_STALLED);
}

static bool DWC_ETH_QOS_is_sw_rx_path_stalled(enum stall_status rx_sw)
{
	return (rx_sw == RX_SW_PATH_STALLED);
}

static unsigned int DWC_ETH_QOS_format_status_output(char *buf, unsigned int buf_len,
						 unsigned int status_bits)
{
	return scnprintf(buf, buf_len,
			 "MAC HW is %s\n"
			 "HW path is %s\n"
			 "SW tx path is %s\n"
			 "SW rx path is %s\n",
			 (status_bits & STATUS_MAC_HW_STALLED) ? "stalled" : "not stalled",
			 (status_bits & STATUS_HW_PATH_STALLED) ? "stalled" : "not stalled",
			 (status_bits & STATUS_SW_TX_STALLED) ? "stalled" : "not stalled",
			 (status_bits & STATUS_SW_RX_STALLED) ? "stalled" : "not stalled");
}

static int DWC_ETH_QOS_trigger_mac_error(struct DWC_ETH_QOS_prv_data *pdata)
{
	u32 val;

	if (!dwc_eth_qos_base_addr) {
		EMACERR("base_addr is NULL\n");
		return -EINVAL;
	}

	val = readl_relaxed((void __iomem *)dwc_eth_qos_base_addr + MAC_CONFIGURATION);
	val &= ~(MAC_TE | MAC_RE);
	writel_relaxed(val, (void __iomem *)dwc_eth_qos_base_addr + MAC_CONFIGURATION);

	pdata->trigger_mac_error_flag = true;
	return 0;
}

static int DWC_ETH_QOS_disable_dma_channel(u32 offset)
{
	u32 val;

	if (!dwc_eth_qos_base_addr) {
		EMACERR("base_addr is NULL\n");
		return -EINVAL;
	}

	if (offset < MAC_DMA_CH0_TX_CONTROL || offset > MAC_DMA_CH2_RX_CONTROL) {
		EMACERR("Invalid DMA channel offset: 0x%x\n", offset);
		return -EINVAL;
	}

	val = readl_relaxed((void __iomem *)dwc_eth_qos_base_addr + offset);
	val &= ~MAC_CH_START;
	writel_relaxed(val, (void __iomem *)dwc_eth_qos_base_addr + offset);

	return 0;
}

static int DWC_ETH_QOS_read_mac_counters(struct DWC_ETH_QOS_prv_data *pdata)
{
	void __iomem *mmc_base;

	if (!dwc_eth_qos_base_addr) {
		EMACERR("base_addr is NULL\n");
		return -EINVAL;
	}

	if (!pdata->new_hm_stats || !pdata->new_hm_stats->cm_hw_stats ||
	    !pdata->new_hm_stats->cm_hw_stats->mmc_cnts) {
		EMACERR("hm_stats or mmc_cnts is NULL\n");
		return -EINVAL;
	}

	mmc_base = (void __iomem *)dwc_eth_qos_base_addr + HM_MMC_BASE;

	pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb =
		readl_relaxed(mmc_base + MMC_TX_OCTETCOUNT_GB);
	pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb =
		readl_relaxed(mmc_base + MMC_RX_OCTETCOUNT_GB);
	pdata->new_hm_stats->cm_hw_stats->mmc_rx_fifo_overflow =
		readl_relaxed(mmc_base + MMC_RX_FIFO_OVERFLOW);

	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_CRC_ERROR);
	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_ALIGN_ERROR);
	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_RUN_ERROR);
	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_JABBER_ERROR);
	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_LENGTH_ERROR);
	pdata->new_hm_stats->cm_hw_stats->iomacro_error +=
		readl_relaxed(mmc_base + MMC_RX_WATCHDOG_ERROR);

	if (pdata->trigger_mac_error_flag)
		pdata->new_hm_stats->cm_hw_stats->iomacro_error++;

	return 0;
}

static int DWC_ETH_QOS_read_dma_stats(struct DWC_ETH_QOS_prv_data *pdata)
{
	void __iomem *base;

	if (!dwc_eth_qos_base_addr || !pdata->new_hm_stats) {
		EMACERR("base_addr or new_hm_stats is NULL\n");
		return -EINVAL;
	}

	base = (void __iomem *)dwc_eth_qos_base_addr;

	/* TX HW channel (CH0) */
	pdata->new_hm_stats->tx_dma_stats[DMA_CH0]->head_pointer =
		readl_relaxed(base + HM_DMA_TX_BASE(TX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH0]->current_pointer =
		readl_relaxed(base + HM_DMA_TX_CUR_DESC(TX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH0]->tail_pointer =
		readl_relaxed(base + HM_DMA_TX_TAIL(TX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH0]->ring_length =
		readl_relaxed(base + HM_DMA_TX_RING_LEN(TX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH0]->channel_number = TX_HW_CHANNEL_NUMBER;

	/* TX SW channel (CH1) */
	pdata->new_hm_stats->tx_dma_stats[DMA_CH1]->head_pointer =
		readl_relaxed(base + HM_DMA_TX_BASE(TX_SW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH1]->current_pointer =
		readl_relaxed(base + HM_DMA_TX_CUR_DESC(TX_SW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH1]->tail_pointer =
		readl_relaxed(base + HM_DMA_TX_TAIL(TX_SW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH1]->ring_length =
		readl_relaxed(base + HM_DMA_TX_RING_LEN(TX_SW_CHANNEL_NUMBER));
	pdata->new_hm_stats->tx_dma_stats[DMA_CH1]->channel_number = TX_SW_CHANNEL_NUMBER;

	/* RX HW channel (CH0) */
	pdata->new_hm_stats->rx_dma_stats[DMA_CH0]->head_pointer =
		readl_relaxed(base + HM_DMA_RX_BASE(RX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH0]->current_pointer =
		readl_relaxed(base + HM_DMA_RX_CUR_DESC(RX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH0]->tail_pointer =
		readl_relaxed(base + HM_DMA_RX_TAIL(RX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH0]->ring_length =
		readl_relaxed(base + HM_DMA_RX_RING_LEN(RX_HW_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH0]->channel_number = RX_HW_CHANNEL_NUMBER;

	/* RX SW unfiltered channel (CH1) */
	pdata->new_hm_stats->rx_dma_stats[DMA_CH1]->head_pointer =
		readl_relaxed(base + HM_DMA_RX_BASE(RX_SW_UNFILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH1]->current_pointer =
		readl_relaxed(base + HM_DMA_RX_CUR_DESC(RX_SW_UNFILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH1]->tail_pointer =
		readl_relaxed(base + HM_DMA_RX_TAIL(RX_SW_UNFILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH1]->ring_length =
		readl_relaxed(base + HM_DMA_RX_RING_LEN(RX_SW_UNFILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH1]->channel_number = RX_SW_UNFILTERED_CHANNEL_NUMBER;

	/* RX SW filtered channel (CH2) */
	pdata->new_hm_stats->rx_dma_stats[DMA_CH2]->head_pointer =
		readl_relaxed(base + HM_DMA_RX_BASE(RX_SW_FILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH2]->current_pointer =
		readl_relaxed(base + HM_DMA_RX_CUR_DESC(RX_SW_FILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH2]->tail_pointer =
		readl_relaxed(base + HM_DMA_RX_TAIL(RX_SW_FILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH2]->ring_length =
		readl_relaxed(base + HM_DMA_RX_RING_LEN(RX_SW_FILTERED_CHANNEL_NUMBER));
	pdata->new_hm_stats->rx_dma_stats[DMA_CH2]->channel_number = RX_SW_FILTERED_CHANNEL_NUMBER;

	pdata->new_hm_stats->dma_debug_status0 =
		readl_relaxed(base + EMAC_DMA_DEBUG_STATUS0);

	return 0;
}

static int DWC_ETH_QOS_read_driver_stats(struct DWC_ETH_QOS_prv_data *pdata)
{
	if (!pdata->new_hm_stats || !pdata->new_hm_stats->sw_path_dvr_stats) {
		EMACERR("sw_path_dvr_stats is NULL\n");
		return -EINVAL;
	}

	pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_n = pdata->xstats.tx_pkt_n;
	pdata->new_hm_stats->sw_path_dvr_stats->rx_pkt_n = pdata->xstats.rx_pkt_n;
	pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack = pdata->xstats.tx_pkt_nw_stack;

	return 0;
}

static int DWC_ETH_QOS_copy_health_monitor_stats(struct health_monitor *old,
					    struct health_monitor *new)
{
	int i;

	if (!old || !new)
		return -EINVAL;

	if (!new->cm_hw_stats || !old->cm_hw_stats ||
	    !new->cm_hw_stats->mmc_cnts || !old->cm_hw_stats->mmc_cnts)
		return -EINVAL;

	memcpy(old->cm_hw_stats->mmc_cnts, new->cm_hw_stats->mmc_cnts,
	       sizeof(struct mmc_counters));
	old->cm_hw_stats->mmc_rx_fifo_overflow = new->cm_hw_stats->mmc_rx_fifo_overflow;
	old->cm_hw_stats->iomacro_error = new->cm_hw_stats->iomacro_error;

	for (i = DMA_CH0; i <= DMA_CH1; i++) {
		if (!new->tx_dma_stats[i] || !old->tx_dma_stats[i])
			return -EINVAL;
		memcpy(old->tx_dma_stats[i], new->tx_dma_stats[i], sizeof(struct dma_stats));
	}

	for (i = DMA_CH0; i <= DMA_CH2; i++) {
		if (!new->rx_dma_stats[i] || !old->rx_dma_stats[i])
			return -EINVAL;
		memcpy(old->rx_dma_stats[i], new->rx_dma_stats[i], sizeof(struct dma_stats));
	}

	old->dma_debug_status0 = new->dma_debug_status0;

	if (!new->sw_path_dvr_stats || !old->sw_path_dvr_stats)
		return -EINVAL;
	memcpy(old->sw_path_dvr_stats, new->sw_path_dvr_stats,
	       sizeof(struct sw_path_driver_stats));

	return 0;
}

static enum stall_status DWC_ETH_QOS_tx_hw_stall_status(struct health_monitor *old,
						    struct health_monitor *new)
{
	bool tail_stuck, cur_stuck, mmc_stuck;

	if (!old || !new)
		return UNKNOWN;

	tail_stuck = DWC_ETH_QOS_is_dma_pointer_stuck(new->tx_dma_stats[0]->tail_pointer,
						  old->tx_dma_stats[0]->tail_pointer);
	cur_stuck  = DWC_ETH_QOS_is_dma_pointer_stuck(new->tx_dma_stats[0]->current_pointer,
						  old->tx_dma_stats[0]->current_pointer);
	mmc_stuck  = DWC_ETH_QOS_is_mac_counter_stuck(
			old->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			new->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb) &&
		     !DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->iomacro_error,
						  new->cm_hw_stats->iomacro_error);

	if (tail_stuck)
		return NO_DATA_AT_ETH;
	if (cur_stuck)
		return TX_HW_PATH_STALLED;
	if (mmc_stuck)
		return MAC_HW_STALLED;

	return NO_STALL;
}

static enum stall_status DWC_ETH_QOS_tx_sw_stall_status(struct health_monitor *old,
						    struct health_monitor *new)
{
	bool nw_stuck, cur_stuck, mmc_stuck;
	u32 tps1;

	if (!old || !new)
		return UNKNOWN;

	nw_stuck  = DWC_ETH_QOS_is_sw_counter_stuck(old->sw_path_dvr_stats->tx_pkt_nw_stack,
					       new->sw_path_dvr_stats->tx_pkt_nw_stack);
	cur_stuck = DWC_ETH_QOS_is_dma_pointer_stuck(old->tx_dma_stats[1]->current_pointer,
						 new->tx_dma_stats[1]->current_pointer);
	mmc_stuck = DWC_ETH_QOS_is_mac_counter_stuck(
			old->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			new->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb) &&
		    !DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->iomacro_error,
						 new->cm_hw_stats->iomacro_error);

        if (cur_stuck && nw_stuck) {
                /* Distinguish stopped DMA (stall) from idle DMA (no traffic).
                 * TPS1 = 0x0 (Stopped) means CH1 TX DMA was disabled.
                 * TPS1 = 0x6 (Suspended) means DMA is running but has no descriptors.
                 */
                tps1 = (new->dma_debug_status0 >> DMA_DEBUG_STATUS0_TX_STATE_POS_CH1) &
                       DMA_DEBUG_STATUS0_TX_STATE_MASK_CH1;
                if (tps1 == DMA_TX_CH1_STATE_STOPPED)
                        return TX_SW_PATH_STALLED;
                return NO_DATA_AT_ETH;
        }

	if (nw_stuck)
		return NO_DATA_AT_ETH;
	if (cur_stuck)
		return TX_SW_PATH_STALLED;
	if (mmc_stuck)
		return MAC_HW_STALLED;

	return NO_STALL;
}

static enum stall_status DWC_ETH_QOS_rx_hw_stall_status(struct health_monitor *old,
						    struct health_monitor *new,
						    bool ipa_suspended)
{
	bool mmc_stuck, ch_stuck;

	if (!old || !new)
		return UNKNOWN;

	mmc_stuck = DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
                                                     new->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb) &&
		    !DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->iomacro_error,
						 new->cm_hw_stats->iomacro_error);
	ch_stuck  = DWC_ETH_QOS_is_rx_channel_pointer_stuck(old->rx_dma_stats[0],
						       new->rx_dma_stats[0]);

	if (mmc_stuck)
		return MAC_HW_STALLED;

	if (ch_stuck) {
		u32 rps0 = (new->dma_debug_status0 >> DMA_DEBUG_STATUS0_RX_STATE_POS_CH0) &
			   DMA_DEBUG_STATUS0_RX_STATE_MASK_CH0;
		if (DWC_ETH_QOS_is_dma_status_faulty(rps0) && !ipa_suspended)
			return RX_HW_PATH_STALLED;
	}

	return NO_STALL;
}

static enum stall_status DWC_ETH_QOS_rx_sw_stall_status(struct health_monitor *old,
						    struct health_monitor *new,
						    int channel)
{
	bool mmc_stuck, ch_stuck, pkt_stuck;

	if (!old || !new)
		return UNKNOWN;

	mmc_stuck = DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
                                                     new->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb) &&
		    !DWC_ETH_QOS_is_mac_counter_stuck(old->cm_hw_stats->iomacro_error,
                                                      new->cm_hw_stats->iomacro_error);
	ch_stuck  = DWC_ETH_QOS_is_rx_channel_pointer_stuck(old->rx_dma_stats[channel],
						       new->rx_dma_stats[channel]);
	pkt_stuck = DWC_ETH_QOS_is_sw_counter_stuck(old->sw_path_dvr_stats->rx_pkt_n,
					       new->sw_path_dvr_stats->rx_pkt_n);

	if (mmc_stuck)
		return MAC_HW_STALLED;

	if (ch_stuck) {
		if (channel == RX_SW_UNFILTERED_CHANNEL_NUMBER) {
			u32 rps1 = (new->dma_debug_status0 >>
				    DMA_DEBUG_STATUS0_RX_STATE_POS_CH1) &
				   DMA_DEBUG_STATUS0_RX_STATE_MASK_CH1;
			if (DWC_ETH_QOS_is_dma_status_faulty(rps1))
				return RX_SW_PATH_STALLED;
		} else if (channel == RX_SW_FILTERED_CHANNEL_NUMBER) {
			u32 rps2 = (new->dma_debug_status0 >>
				    DMA_DEBUG_STATUS0_RX_STATE_POS_CH2) &
				   DMA_DEBUG_STATUS0_RX_STATE_MASK_CH2;
			if (DWC_ETH_QOS_is_dma_status_faulty(rps2))
				return RX_SW_PATH_STALLED;
		} else {
			return UNKNOWN;
		}
	} else if (pkt_stuck) {
		return RX_SW_PATH_STALLED;
	}

	return NO_STALL;
}

static void DWC_ETH_QOS_dump_dma_stats(struct DWC_ETH_QOS_prv_data *pdata)
{
	struct health_monitor *old_hm = pdata->old_hm_stats;
	struct health_monitor *new_hm = pdata->new_hm_stats;
	int i;

	for (i = 0; i < 2; i++) {
		if (!new_hm->tx_dma_stats[i])
			continue;
		EMACDBG("TX_CH%d: chan_num=%u old[head=0x%llx cur=0x%llx tail=0x%llx ring_len=%u] "
			"new[head=0x%llx cur=0x%llx tail=0x%llx ring_len=%u]\n",
			i, new_hm->tx_dma_stats[i]->channel_number,
			(u64)old_hm->tx_dma_stats[i]->head_pointer,
			(u64)old_hm->tx_dma_stats[i]->current_pointer,
			(u64)old_hm->tx_dma_stats[i]->tail_pointer,
			old_hm->tx_dma_stats[i]->ring_length,
			(u64)new_hm->tx_dma_stats[i]->head_pointer,
			(u64)new_hm->tx_dma_stats[i]->current_pointer,
			(u64)new_hm->tx_dma_stats[i]->tail_pointer,
			new_hm->tx_dma_stats[i]->ring_length);
	}

	for (i = 0; i < 3; i++) {
		if (!new_hm->rx_dma_stats[i])
			continue;
		EMACDBG("RX_CH%d: chan_num=%u old[head=0x%llx cur=0x%llx tail=0x%llx ring_len=%u] "
			"new[head=0x%llx cur=0x%llx tail=0x%llx ring_len=%u]\n",
			i, new_hm->rx_dma_stats[i]->channel_number,
			(u64)old_hm->rx_dma_stats[i]->head_pointer,
			(u64)old_hm->rx_dma_stats[i]->current_pointer,
			(u64)old_hm->rx_dma_stats[i]->tail_pointer,
			old_hm->rx_dma_stats[i]->ring_length,
			(u64)new_hm->rx_dma_stats[i]->head_pointer,
			(u64)new_hm->rx_dma_stats[i]->current_pointer,
			(u64)new_hm->rx_dma_stats[i]->tail_pointer,
			new_hm->rx_dma_stats[i]->ring_length);
	}

	EMACDBG("dma_debug: old=0x%x new=0x%x\n",
		old_hm->dma_debug_status0, new_hm->dma_debug_status0);
}

static unsigned int DWC_ETH_QOS_get_stall_status_bits(struct DWC_ETH_QOS_prv_data *pdata,
						  bool use_l3_l4, bool ipa_suspended)
{
	unsigned int status_bits = 0;
	enum stall_status tx_hw, tx_sw, rx_hw, rx_sw = NO_STALL;

        tx_hw = DWC_ETH_QOS_tx_hw_stall_status(pdata->old_hm_stats, pdata->new_hm_stats);
	tx_sw = DWC_ETH_QOS_tx_sw_stall_status(pdata->old_hm_stats, pdata->new_hm_stats);
	rx_hw = DWC_ETH_QOS_rx_hw_stall_status(pdata->old_hm_stats, pdata->new_hm_stats,
					  ipa_suspended);

	if (use_l3_l4) {
		pdata->sw_rx_filtered_ch_status =
			DWC_ETH_QOS_rx_sw_stall_status(pdata->old_hm_stats, pdata->new_hm_stats,
						  RX_SW_FILTERED_CHANNEL_NUMBER);
	}

	if (ipa_suspended) {
		pdata->sw_rx_unfiltered_ch_status =
			DWC_ETH_QOS_rx_sw_stall_status(pdata->old_hm_stats, pdata->new_hm_stats,
						  RX_SW_UNFILTERED_CHANNEL_NUMBER);
	}

	if (pdata->sw_rx_filtered_ch_status == RX_SW_PATH_STALLED ||
	    pdata->sw_rx_unfiltered_ch_status == RX_SW_PATH_STALLED)
		rx_sw = RX_SW_PATH_STALLED;

	if (DWC_ETH_QOS_is_mac_hw_stalled(tx_hw, tx_sw, rx_hw, rx_sw)) {
		status_bits |= STATUS_MAC_HW_STALLED;
		pdata->hm_counters->mac_hw_stall_count++;
		EMACDBG("MAC_HW_STALLED: tx_hw=%d tx_sw=%d rx_hw=%d rx_sw=%d count=%lu "
			"old[mmc_tx=%u mmc_rx=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx "
			"tx_pkt_n=%u rx_pkt_n=%u tx_pkt_nw=%u dma_debug=0x%x] "
			"new[mmc_tx=%u mmc_rx=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx "
			"tx_pkt_n=%u rx_pkt_n=%u tx_pkt_nw=%u dma_debug=0x%x]\n",
			tx_hw, tx_sw, rx_hw, rx_sw, pdata->hm_counters->mac_hw_stall_count,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			(u64)pdata->old_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->tx_dma_stats[1]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->old_hm_stats->sw_path_dvr_stats->tx_pkt_n,
			pdata->old_hm_stats->sw_path_dvr_stats->rx_pkt_n,
			pdata->old_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack,
			pdata->old_hm_stats->dma_debug_status0,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			(u64)pdata->new_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->tx_dma_stats[1]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_n,
			pdata->new_hm_stats->sw_path_dvr_stats->rx_pkt_n,
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack,
			pdata->new_hm_stats->dma_debug_status0);
	}
	if (DWC_ETH_QOS_is_hw_path_stalled(tx_hw, rx_hw)) {
		status_bits |= STATUS_HW_PATH_STALLED;
		pdata->hm_counters->hw_path_stall_count++;
		EMACDBG("HW_PATH_STALLED: tx_hw=%d rx_hw=%d count=%lu "
			"old[mmc_tx=%u mmc_rx=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx dma_debug=0x%x] "
			"new[mmc_tx=%u mmc_rx=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx dma_debug=0x%x]\n",
			tx_hw, rx_hw, pdata->hm_counters->hw_path_stall_count,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			(u64)pdata->old_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->tx_dma_stats[1]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->old_hm_stats->dma_debug_status0,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			(u64)pdata->new_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->tx_dma_stats[1]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->new_hm_stats->dma_debug_status0);
	}
	if (DWC_ETH_QOS_is_sw_tx_path_stalled(tx_sw)) {
		status_bits |= STATUS_SW_TX_STALLED;
		pdata->hm_counters->sw_tx_path_stall_count++;
		EMACDBG("SW_TX_PATH_STALLED: tx_sw=%d count=%lu "
			"old[tx_pkt_n=%u tx_pkt_nw=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"mmc_tx=%u dma_debug=0x%x] "
			"new[tx_pkt_n=%u tx_pkt_nw=%u tx_ch0_cur=0x%llx tx_ch1_cur=0x%llx "
			"mmc_tx=%u dma_debug=0x%x]\n",
			tx_sw, pdata->hm_counters->sw_tx_path_stall_count,
			pdata->old_hm_stats->sw_path_dvr_stats->tx_pkt_n,
			pdata->old_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack,
			(u64)pdata->old_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->tx_dma_stats[1]->current_pointer,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->old_hm_stats->dma_debug_status0,
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_n,
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack,
			(u64)pdata->new_hm_stats->tx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->tx_dma_stats[1]->current_pointer,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb,
			pdata->new_hm_stats->dma_debug_status0);
	}
	if (DWC_ETH_QOS_is_sw_rx_path_stalled(rx_sw)) {
		status_bits |= STATUS_SW_RX_STALLED;
		pdata->hm_counters->sw_rx_path_stall_count++;
		EMACDBG("SW_RX_PATH_STALLED: rx_sw=%d count=%lu "
			"old[rx_pkt_n=%u rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx "
			"mmc_rx=%u dma_debug=0x%x] "
			"new[rx_pkt_n=%u rx_ch0_cur=0x%llx rx_ch1_cur=0x%llx rx_ch2_cur=0x%llx "
			"mmc_rx=%u dma_debug=0x%x]\n",
			rx_sw, pdata->hm_counters->sw_rx_path_stall_count,
			pdata->old_hm_stats->sw_path_dvr_stats->rx_pkt_n,
			(u64)pdata->old_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->old_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->old_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			pdata->old_hm_stats->dma_debug_status0,
			pdata->new_hm_stats->sw_path_dvr_stats->rx_pkt_n,
			(u64)pdata->new_hm_stats->rx_dma_stats[0]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[1]->current_pointer,
			(u64)pdata->new_hm_stats->rx_dma_stats[2]->current_pointer,
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb,
			pdata->new_hm_stats->dma_debug_status0);
	}

	if (status_bits)
		DWC_ETH_QOS_dump_dma_stats(pdata);

	return status_bits;
}

static int DWC_ETH_QOS_get_gcc_rgmii_offset(struct DWC_ETH_QOS_prv_data *pdata)
{
	struct resource *resource;
	unsigned long gcc_rgmii_base, gcc_rgmii_size;

	resource = platform_get_resource_byname(pdata->pdev, IORESOURCE_MEM, "gcc_rgmii");
	if (!resource) {
		EMACERR("Resource gcc_rgmii not found\n");
		return -EINVAL;
	}

	gcc_rgmii_base = resource->start;
	gcc_rgmii_size = resource_size(resource);

	EMACDBG("gcc_rgmii_base = 0x%lx, size = 0x%lx\n", gcc_rgmii_base, gcc_rgmii_size);

	pdata->gcc_rgmii_base_addr = ioremap(gcc_rgmii_base, gcc_rgmii_size);
	if (!pdata->gcc_rgmii_base_addr) {
		EMACERR("cannot map GCC_EMAC_RGMII_CBCR reg memory\n");
		return -EIO;
	}

	return 0;
}

static int DWC_ETH_QOS_reset_rgmii_clk(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret;
	u32 val;

	clk_disable_unprepare(pdata->res_data->rgmii_clk);

	val = readl(pdata->gcc_rgmii_base_addr);
	val |= EMAC_RGMII_ARES_MASK;
	writel(val, pdata->gcc_rgmii_base_addr);

	usleep_range(10000, 20000);

	val = readl(pdata->gcc_rgmii_base_addr);
	val &= ~EMAC_RGMII_ARES_MASK;
	writel(val, pdata->gcc_rgmii_base_addr);

	ret = clk_prepare_enable(pdata->res_data->rgmii_clk);
	if (ret) {
		EMACERR("clk_prepare_enable failed: %d\n", ret);
		return ret;
	}

	clk_set_rate(pdata->res_data->rgmii_clk, pdata->rgmii_clk_rate);

	return 0;
}

/* Forward declaration for DWC_ETH_QOS_perform_health_recovery defined in yheader.h */

static int DWC_ETH_QOS_mac_recovery(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret = 0;
        int saved_mac2mac_en = dwc_eth_qos_res_data.mac2mac_en;
        int saved_mac2mac_speed = dwc_eth_qos_res_data.mac2mac_rgmii_speed;

	if (!pdata) {
		EMACERR("pdata is NULL\n");
		return -EINVAL;
	}

	dwc_eth_qos_res_data.mac2mac_en = 1;
	dwc_eth_qos_res_data.mac2mac_rgmii_speed = pdata->speed;
	rtnl_lock();
        if (pdata->irq_number > 0)
               disable_irq(pdata->irq_number);

        DWC_ETH_QOS_stop_all_ch_tx_dma(pdata);
        netif_carrier_off(pdata->dev);

	dev_close(pdata->dev);

	if (pdata->gcc_rgmii_base_addr) {
		ret = DWC_ETH_QOS_reset_rgmii_clk(pdata);
		if (ret) {
			EMACERR("Failed to reset RGMII clk: %d\n", ret);
			goto unlock;
		}
	}

	usleep_range(10000, 20000);

	ret = dev_open(pdata->dev);
	if (ret)
		EMACERR("Failed to reopen device: %d\n", ret);

unlock:
	rtnl_unlock();
	dwc_eth_qos_res_data.mac2mac_en = saved_mac2mac_en;
	dwc_eth_qos_res_data.mac2mac_rgmii_speed = saved_mac2mac_speed;

	if (!ret) {
		DWC_ETH_QOS_reset_mmc_counters(pdata);
		pdata->trigger_mac_error_flag = false;
		pdata->hm_counters->mac_hw_recovery_count++;
	}

	return ret;
}

/* Sysfs show callbacks */
static ssize_t DWC_ETH_QOS_show_health_status(struct kobject *kobj,
					  struct kobj_attribute *attr,
					  char *user_buf)
{
	struct net_device *netdev;
	struct DWC_ETH_QOS_prv_data *pdata;
	struct device *parent;
	unsigned int len = 0, buf_len = 2000;
	unsigned int status_bits;
	bool use_l3_l4, ipa_suspended;
	char *buf;
	int ret;

	parent = kobj_to_dev(kobj->parent);
	if (!parent)
		return -EINVAL;

	netdev = to_net_dev(parent);
	if (!netdev)
		return -EINVAL;

	pdata = netdev_priv(netdev);
	if (!pdata)
		return -EINVAL;

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	if (!netif_running(netdev)) {
		len += scnprintf(buf + len, buf_len - len, "netif is not running\n");
		goto copy_to_user;
	}

	if (!netif_carrier_ok(netdev)) {
		len += scnprintf(buf + len, buf_len - len, "phy link down\n");
		goto copy_to_user;
	}

	ret = DWC_ETH_QOS_read_mac_counters(pdata);
	if (ret) {
		len += scnprintf(buf + len, buf_len - len, "Failed to read MAC counters\n");
		goto copy_to_user;
	}

	ret = DWC_ETH_QOS_read_dma_stats(pdata);
	if (ret) {
		len += scnprintf(buf + len, buf_len - len, "Failed to read DMA stats\n");
		goto copy_to_user;
	}

	ret = DWC_ETH_QOS_read_driver_stats(pdata);
	if (ret) {
		len += scnprintf(buf + len, buf_len - len, "Failed to read driver stats\n");
		goto copy_to_user;
	}

	use_l3_l4 = (pdata->num_l3_l4_filters > 0);
	ipa_suspended = pdata->prv_ipa.ipa_offload_susp;

	status_bits = DWC_ETH_QOS_get_stall_status_bits(pdata, use_l3_l4, ipa_suspended);
	len += DWC_ETH_QOS_format_status_output(buf + len, buf_len - len, status_bits);

	len += scnprintf(buf + len, buf_len - len, "L3/L4 filters count: %d\n",
			 pdata->num_l3_l4_filters);
	len += scnprintf(buf + len, buf_len - len, "ipa_offload_suspended: %d\n",
			 ipa_suspended);

	ret = DWC_ETH_QOS_copy_health_monitor_stats(pdata->old_hm_stats, pdata->new_hm_stats);
	if (ret) {
		EMACERR("Failed to copy health monitor stats: %d\n", ret);
		kfree(buf);
		return ret;
	}

copy_to_user:
	if (len > buf_len)
		len = buf_len;
	EMACDBG("%s", buf);
	memcpy(user_buf, buf, len);
	kfree(buf);
	return len;
}

static ssize_t DWC_ETH_QOS_show_health_stats(struct kobject *kobj,
					 struct kobj_attribute *attr,
					 char *user_buf)
{
	struct net_device *netdev;
	struct DWC_ETH_QOS_prv_data *pdata;
	struct device *parent;
	unsigned int len = 0, buf_len = 2000;
	char *buf;
	int i;

	parent = kobj_to_dev(kobj->parent);
	netdev = to_net_dev(parent);
	if (!netdev)
		return -EINVAL;

	pdata = netdev_priv(netdev);
	if (!pdata)
		return -EINVAL;

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	len += scnprintf(buf + len, buf_len - len, "\nHealth_monitor stats dump\n");
	len += scnprintf(buf + len, buf_len - len, "\nCommon stats\n");

	if (pdata->new_hm_stats && pdata->new_hm_stats->cm_hw_stats &&
	    pdata->new_hm_stats->cm_hw_stats->mmc_cnts) {
		len += scnprintf(buf + len, buf_len - len, "mmc_tx_octetcount_gb  =  0x%x\n",
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_tx_octetcount_gb);
		len += scnprintf(buf + len, buf_len - len, "mmc_rx_octetcount_gb  =  0x%x\n",
			pdata->new_hm_stats->cm_hw_stats->mmc_cnts->mmc_rx_octetcount_gb);
	}

	if (pdata->new_hm_stats && pdata->new_hm_stats->cm_hw_stats) {
		len += scnprintf(buf + len, buf_len - len, "mmc_rx_fifo_overflow  =  0x%x\n",
			pdata->new_hm_stats->cm_hw_stats->mmc_rx_fifo_overflow);
		len += scnprintf(buf + len, buf_len - len, "iomacro_error  =  0x%x\n",
			pdata->new_hm_stats->cm_hw_stats->iomacro_error);
	}

	len += scnprintf(buf + len, buf_len - len, "\nDMA stats\n");

	if (pdata->new_hm_stats) {
		for (i = DMA_CH0; i <= DMA_CH1; i++) {
			if (!pdata->new_hm_stats->tx_dma_stats[i])
				continue;
			len += scnprintf(buf + len, buf_len - len,
				"\nChannel%d tx stats\n", i);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_tx_base_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->tx_dma_stats[i]->head_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_tx_current_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->tx_dma_stats[i]->current_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_tx_tail_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->tx_dma_stats[i]->tail_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_tx_ring_length  =  0x%x\n", i,
				pdata->new_hm_stats->tx_dma_stats[i]->ring_length);
		}
		for (i = DMA_CH0; i <= DMA_CH2; i++) {
			if (!pdata->new_hm_stats->rx_dma_stats[i])
				continue;
			len += scnprintf(buf + len, buf_len - len,
				"\nChannel%d rx stats\n", i);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_rx_base_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->rx_dma_stats[i]->head_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_rx_current_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->rx_dma_stats[i]->current_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_rx_tail_pointer  =  0x%llx\n", i,
				(u64)pdata->new_hm_stats->rx_dma_stats[i]->tail_pointer);
			len += scnprintf(buf + len, buf_len - len,
				"dma_channel%d_rx_ring_length  =  0x%x\n", i,
				pdata->new_hm_stats->rx_dma_stats[i]->ring_length);
		}
		len += scnprintf(buf + len, buf_len - len,
			"dma_debug_status0  =  0x%x\n",
			pdata->new_hm_stats->dma_debug_status0);
	}

	len += scnprintf(buf + len, buf_len - len, "\nSW path stats\n");
	if (pdata->new_hm_stats && pdata->new_hm_stats->sw_path_dvr_stats) {
		len += scnprintf(buf + len, buf_len - len, "tx_pkt_n  =  %u\n",
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_n);
		len += scnprintf(buf + len, buf_len - len, "rx_pkt_n  =  %u\n",
			pdata->new_hm_stats->sw_path_dvr_stats->rx_pkt_n);
		len += scnprintf(buf + len, buf_len - len, "tx_pkt_nw_stack  =  %u\n",
			pdata->new_hm_stats->sw_path_dvr_stats->tx_pkt_nw_stack);
	}

	if (pdata->hm_counters) {
		len += scnprintf(buf + len, buf_len - len, "\nHM counters\n");
		len += scnprintf(buf + len, buf_len - len, "mac_hw_stall_count  =  %lu\n",
			pdata->hm_counters->mac_hw_stall_count);
		len += scnprintf(buf + len, buf_len - len, "hw_path_stall_count  =  %lu\n",
			pdata->hm_counters->hw_path_stall_count);
		len += scnprintf(buf + len, buf_len - len, "sw_tx_path_stall_count  =  %lu\n",
			pdata->hm_counters->sw_tx_path_stall_count);
		len += scnprintf(buf + len, buf_len - len, "sw_rx_path_stall_count  =  %lu\n",
			pdata->hm_counters->sw_rx_path_stall_count);
		len += scnprintf(buf + len, buf_len - len, "mac_hw_recovery_count  =  %lu\n",
			pdata->hm_counters->mac_hw_recovery_count);
		len += scnprintf(buf + len, buf_len - len, "sw_tx_path_recovery_count  =  %lu\n",
			pdata->hm_counters->sw_tx_path_recovery_count);
		len += scnprintf(buf + len, buf_len - len, "sw_rx_path_recovery_count  =  %lu\n",
			pdata->hm_counters->sw_rx_path_recovery_count);
	}

	if (len > buf_len)
		len = buf_len;
	EMACDBG("%s", buf);
	memcpy(user_buf, buf, len);
	kfree(buf);
	return len;
}

static ssize_t DWC_ETH_QOS_show_health_recovery(struct kobject *kobj,
					    struct kobj_attribute *attr,
					    char *user_buf)
{
	unsigned int len = 0, buf_len = 512;
	char *buf;

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	len += scnprintf(buf + len, buf_len - len, "Write to trigger recovery:\n");
	len += scnprintf(buf + len, buf_len - len, "0.tx recovery\n");
	len += scnprintf(buf + len, buf_len - len, "1.rx recovery\n");
	len += scnprintf(buf + len, buf_len - len, "2.hw (MAC) reset recovery\n");

	if (len > buf_len)
		len = buf_len;
	memcpy(user_buf, buf, len);
	kfree(buf);
	return len;
}

/* Forward declaration for DWC_ETH_QOS_perform_health_recovery (defined in drv.c) */
void DWC_ETH_QOS_perform_health_recovery(struct DWC_ETH_QOS_prv_data *pdata,
					  u32 channel, enum direction dir);

static ssize_t DWC_ETH_QOS_store_health_recovery(struct kobject *kobj,
					     struct kobj_attribute *attr,
					     const char *user_buf, size_t size)
{
	struct net_device *netdev;
	struct DWC_ETH_QOS_prv_data *pdata;
	struct device *parent;
	char *in_buf;
	int direction = -1, ret = 0;
	u32 channel = 0;
	bool use_l3_l4, ipa_suspended;

	in_buf = kstrdup(user_buf, GFP_KERNEL);
	if (!in_buf)
		return -ENOMEM;

	parent = kobj_to_dev(kobj->parent);
	if (!parent) { ret = -EINVAL; goto free_buf; }

	netdev = to_net_dev(parent);
	if (!netdev) { ret = -EINVAL; goto free_buf; }

	pdata = netdev_priv(netdev);
	if (!pdata) { ret = -EINVAL; goto free_buf; }

	if (!netif_running(netdev) || !netif_carrier_ok(netdev)) {
		EMACERR("netif not running or phy link down\n");
		ret = -EINVAL;
		goto free_buf;
	}

	ret = kstrtoint(in_buf, 0, &direction);
	if (ret) {
		EMACERR("Error reading option from user\n");
		goto free_buf;
	}

	switch (direction) {
	case DIRECTION_TX:
		channel = TX_SW_CHANNEL_NUMBER;
		DWC_ETH_QOS_perform_health_recovery(pdata, channel, DIRECTION_TX);
		DWC_ETH_QOS_reset_dma_channel_stats(pdata, channel, DIRECTION_TX);
		pdata->hm_counters->sw_tx_path_recovery_count++;
		break;

	case DIRECTION_RX:
		use_l3_l4 = (pdata->num_l3_l4_filters > 0);
		ipa_suspended = pdata->prv_ipa.ipa_offload_susp;

		if (pdata->sw_rx_unfiltered_ch_status && ipa_suspended) {
			channel = RX_SW_UNFILTERED_CHANNEL_NUMBER;
			DWC_ETH_QOS_perform_health_recovery(pdata, channel, DIRECTION_RX);
			DWC_ETH_QOS_reset_dma_channel_stats(pdata, channel, DIRECTION_RX);
		}

		if (pdata->sw_rx_filtered_ch_status && use_l3_l4) {
			channel = RX_SW_FILTERED_CHANNEL_NUMBER;
			DWC_ETH_QOS_perform_health_recovery(pdata, channel, DIRECTION_RX);
			DWC_ETH_QOS_reset_dma_channel_stats(pdata, channel, DIRECTION_RX);
		}

		pdata->hm_counters->sw_rx_path_recovery_count++;
		break;

	case HW_RESET_RECOVERY:
		ret = DWC_ETH_QOS_mac_recovery(pdata);
		if (ret)
			EMACERR("MAC recovery failed: %d\n", ret);
		break;

	default:
		EMACERR("Invalid direction: %d\n", direction);
		ret = -EINVAL;
		goto free_buf;
	}

	kfree(in_buf);
	return size;

free_buf:
	kfree(in_buf);
	return ret;
}

static ssize_t DWC_ETH_QOS_show_health_trigger_stall(struct kobject *kobj,
						 struct kobj_attribute *attr,
						 char *user_buf)
{
	unsigned int len = 0, buf_len = 512;
	char *buf;

	buf = kzalloc(buf_len, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	len += scnprintf(buf + len, buf_len - len, "Write to trigger stall:\n");
	len += scnprintf(buf + len, buf_len - len, "0.trigger MAC error\n");
	len += scnprintf(buf + len, buf_len - len, "1.trigger DMA CH0 TX error\n");
	len += scnprintf(buf + len, buf_len - len, "2.trigger DMA CH0 RX error\n");
	len += scnprintf(buf + len, buf_len - len, "3.trigger DMA CH1 TX error\n");
	len += scnprintf(buf + len, buf_len - len, "4.trigger DMA CH2 RX error\n");
	len += scnprintf(buf + len, buf_len - len, "5.halt all errors\n");

	if (len > buf_len)
		len = buf_len;
	memcpy(user_buf, buf, len);
	kfree(buf);
	return len;
}

static ssize_t DWC_ETH_QOS_store_health_trigger_stall(struct kobject *kobj,
						  struct kobj_attribute *attr,
						  const char *user_buf, size_t size)
{
	struct net_device *netdev;
	struct DWC_ETH_QOS_prv_data *pdata;
	struct device *parent;
	char *in_buf;
	int error_type = -1, ret = 0;
	u32 dma_channel = 0;

	in_buf = kstrdup(user_buf, GFP_KERNEL);
	if (!in_buf)
		return -ENOMEM;

	parent = kobj_to_dev(kobj->parent);
	if (!parent) { ret = -EINVAL; goto free_buf; }
	netdev = to_net_dev(parent);
	if (!netdev) { ret = -EINVAL; goto free_buf; }
	pdata = netdev_priv(netdev);
	if (!pdata) { ret = -EINVAL; goto free_buf; }

	ret = kstrtoint(in_buf, 0, &error_type);
	if (ret) {
		EMACERR("Error reading option from user\n");
		goto free_buf;
	}

	if (error_type < TRIGGER_MAC_ERROR || error_type > TRIGGER_HALT_ERRORS) {
		EMACERR("Invalid error type: %d\n", error_type);
		ret = -EINVAL;
		goto free_buf;
	}

	pdata->last_triggered_error = error_type;

	switch (error_type) {
	case TRIGGER_MAC_ERROR:
		ret = DWC_ETH_QOS_trigger_mac_error(pdata);
		if (ret)
			EMACERR("Failed to trigger MAC error: %d\n", ret);
		break;

	case TRIGGER_DMA_CH0_TX_ERROR:
		DWC_ETH_QOS_disable_dma_channel(MAC_DMA_CH0_INTERRUPT_ENABLE);
		dma_channel = MAC_DMA_CH0_TX_CONTROL;
		DWC_ETH_QOS_disable_dma_channel(dma_channel);
		break;

	case TRIGGER_DMA_CH0_RX_ERROR:
		dma_channel = MAC_DMA_CH0_RX_CONTROL;
		DWC_ETH_QOS_disable_dma_channel(dma_channel);
		break;

	case TRIGGER_DMA_CH1_TX_ERROR:
		dma_channel = MAC_DMA_CH1_TX_CONTROL;
		DWC_ETH_QOS_disable_dma_channel(dma_channel);
		break;

	case TRIGGER_DMA_CH2_RX_ERROR:
		dma_channel = MAC_DMA_CH2_RX_CONTROL;
		DWC_ETH_QOS_disable_dma_channel(dma_channel);
		break;

	case TRIGGER_HALT_ERRORS:
		pdata->trigger_mac_error_flag = false;
		ret = DWC_ETH_QOS_mac_recovery(pdata);
		if (ret)
			EMACERR("MAC recovery failed: %d\n", ret);
		break;
	}

	kfree(in_buf);
	return size;

free_buf:
	kfree(in_buf);
	return ret;
}

static struct kobj_attribute kattr_hm_status =
	__ATTR(status, ETHQOS_HM_SYSFS_DEV_ATTR_PERMS,
	       DWC_ETH_QOS_show_health_status, NULL);
static struct kobj_attribute kattr_hm_stats =
	__ATTR(stats, ETHQOS_HM_SYSFS_DEV_ATTR_PERMS,
	       DWC_ETH_QOS_show_health_stats, NULL);
static struct kobj_attribute kattr_hm_recovery =
	__ATTR(recovery, ETHQOS_HM_SYSFS_DEV_ATTR_PERMS,
	       DWC_ETH_QOS_show_health_recovery, DWC_ETH_QOS_store_health_recovery);
static struct kobj_attribute kattr_hm_trigger_stall =
	__ATTR(trigger_stall, ETHQOS_HM_SYSFS_DEV_ATTR_PERMS,
	       DWC_ETH_QOS_show_health_trigger_stall, DWC_ETH_QOS_store_health_trigger_stall);

static int DWC_ETH_QOS_create_healthmonitor_sysfs(struct DWC_ETH_QOS_prv_data *pdata)
{
	struct net_device *netdev;
	int ret;

	if (!pdata) {
		EMACERR("pdata is NULL %s\n", __func__);
		return -EINVAL;
	}

	netdev = pdata->dev;
	if (!netdev) {
		EMACERR("%s: netdev is NULL\n", __func__);
		return -EINVAL;
	}

	pdata->hm_sysfs_kobj = kobject_create_and_add("health_monitor", &netdev->dev.kobj);
	if (!pdata->hm_sysfs_kobj) {
		EMACERR("Unable to create health_monitor kobject\n");
		goto fail;
	}

	ret = sysfs_create_file(pdata->hm_sysfs_kobj, &kattr_hm_status.attr);
	if (ret) {
		EMACERR("unable to create status hm_sysfs node\n");
		goto fail;
	}

	ret = sysfs_create_file(pdata->hm_sysfs_kobj, &kattr_hm_stats.attr);
	if (ret) {
		EMACERR("unable to create stats hm_sysfs node\n");
		goto fail;
	}

	ret = sysfs_create_file(pdata->hm_sysfs_kobj, &kattr_hm_recovery.attr);
	if (ret) {
		EMACERR("unable to create recovery hm_sysfs node\n");
		goto fail;
	}

	if (pparams.is_debug_hm_enabled) {
		ret = sysfs_create_file(pdata->hm_sysfs_kobj, &kattr_hm_trigger_stall.attr);
		if (ret) {
			EMACERR("unable to create trigger_stall hm_sysfs node\n");
			goto fail;
		}
	}

	return 0;

fail:
	kobject_put(pdata->hm_sysfs_kobj);
	pdata->hm_sysfs_kobj = NULL;
	return -ENOMEM;
}

static int DWC_ETH_QOS_initialize_healthmonitor(struct DWC_ETH_QOS_prv_data *pdata)
{
	int ret;

	if (!pdata) {
		EMACERR("pdata is NULL\n");
		return -EINVAL;
	}

	ret = DWC_ETH_QOS_get_gcc_rgmii_offset(pdata);
	if (ret) {
		EMACERR("Failed to get GCC RGMII offset: %d\n", ret);
		return ret;
	}

	pdata->old_hm_stats = kzalloc(sizeof(struct health_monitor), GFP_KERNEL);
	if (!pdata->old_hm_stats)
		return -ENOMEM;

	pdata->new_hm_stats = kzalloc(sizeof(struct health_monitor), GFP_KERNEL);
	if (!pdata->new_hm_stats) {
		ret = -ENOMEM;
		goto free_old_hm_stats;
	}

	ret = DWC_ETH_QOS_alloc_hm_stats(pdata->new_hm_stats);
	if (ret) {
		EMACERR("Failed to allocate new health monitor stats\n");
		goto free_new_hm_stats;
	}

	ret = DWC_ETH_QOS_alloc_hm_stats(pdata->old_hm_stats);
	if (ret) {
		EMACERR("Failed to allocate old health monitor stats\n");
		goto free_new_hm_stats_data;
	}

	pdata->hm_counters = kzalloc(sizeof(struct health_monitor_counters), GFP_KERNEL);
	if (!pdata->hm_counters) {
		ret = -ENOMEM;
		goto free_old_hm_stats_data;
	}

	pdata->trigger_mac_error_flag = false;
	pdata->last_triggered_error = INVALID_ERROR;
	pdata->sw_rx_unfiltered_ch_status = NO_STALL;
	pdata->sw_rx_filtered_ch_status = NO_STALL;

	ret = DWC_ETH_QOS_create_healthmonitor_sysfs(pdata);
	if (ret) {
		EMACERR("Failed to create health monitor sysfs: %d\n", ret);
		goto free_hm_counters;
	}

	return 0;

free_hm_counters:
	kfree(pdata->hm_counters);
	pdata->hm_counters = NULL;

free_old_hm_stats_data:
	DWC_ETH_QOS_free_hm_stats(pdata->old_hm_stats);

free_new_hm_stats_data:
	DWC_ETH_QOS_free_hm_stats(pdata->new_hm_stats);

free_new_hm_stats:
	kfree(pdata->new_hm_stats);
	pdata->new_hm_stats = NULL;

free_old_hm_stats:
	kfree(pdata->old_hm_stats);
	pdata->old_hm_stats = NULL;

	return ret;
}

static int DWC_ETH_QOS_cleanup_healthmonitor(struct DWC_ETH_QOS_prv_data *pdata)
{
	if (!pdata)
		return -EINVAL;

	if (pdata->hm_sysfs_kobj) {
		kobject_put(pdata->hm_sysfs_kobj);
		pdata->hm_sysfs_kobj = NULL;
	}

	kfree(pdata->hm_counters);
	pdata->hm_counters = NULL;

	if (pdata->old_hm_stats) {
		DWC_ETH_QOS_free_hm_stats(pdata->old_hm_stats);
		kfree(pdata->old_hm_stats);
		pdata->old_hm_stats = NULL;
	}

	if (pdata->new_hm_stats) {
		DWC_ETH_QOS_free_hm_stats(pdata->new_hm_stats);
		kfree(pdata->new_hm_stats);
		pdata->new_hm_stats = NULL;
	}

	if (pdata->gcc_rgmii_base_addr) {
		iounmap(pdata->gcc_rgmii_base_addr);
		pdata->gcc_rgmii_base_addr = NULL;
	}

	return 0;
}

/* ============================================================
 * end Health Monitor
 * ============================================================ */

static int DWC_ETH_QOS_configure_netdevice(struct platform_device *pdev)
{
	struct DWC_ETH_QOS_prv_data *pdata = NULL;
	struct net_device *dev = NULL;
	int ret = 0, i = 0;
	struct hw_if_struct *hw_if = NULL;
	struct desc_if_struct *desc_if = NULL;
	UCHAR tx_q_count = 0, rx_q_count = 0;
	u32 dma_bit_mask = EMAC_DEFAULT_BIT_ADDRESSING;
	int phydata = 0;

	EMACDBG("--> DWC_ETH_QOS_configure_netdevice\n");

	/* queue count */
	tx_q_count = get_tx_queue_count();
	rx_q_count = get_rx_queue_count();

	dev = alloc_etherdev_mqs(sizeof(struct DWC_ETH_QOS_prv_data),
				 tx_q_count, rx_q_count);
	if (!dev) {
		dev_alert(&pdev->dev, "Unable to alloc new net device\n");
		ret = -ENOMEM;
		goto err_out_dev_failed;
	}

	if (pparams.is_valid_mac_addr == true)
		ether_addr_copy(dev_addr, pparams.mac_addr);
	else
		DWC_ETH_QOS_read_mac_addr_from_config();

	dev->dev_addr[0] = dev_addr[0];
	dev->dev_addr[1] = dev_addr[1];
	dev->dev_addr[2] = dev_addr[2];
	dev->dev_addr[3] = dev_addr[3];
	dev->dev_addr[4] = dev_addr[4];
	dev->dev_addr[5] = dev_addr[5];

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 14, 0)
	dev->max_mtu = DWC_ETH_QOS_MAX_SUPPORTED_MTU;
#endif

	/* IEMAC TODO: Register base address
	 * dev->base_addr = dwc_eth_qos_base_addr;
	 */
	SET_NETDEV_DEV(dev, &pdev->dev);
	pdata = netdev_priv(dev);
	gDWC_ETH_QOS_prv_data = pdata;

	EMACDBG("gDWC_ETH_QOS_prv_data 0x%pK \n", gDWC_ETH_QOS_prv_data);
	DWC_ETH_QOS_init_all_fptrs(pdata);
	hw_if = &pdata->hw_if;
	desc_if = &pdata->desc_if;
	pdata->res_data = &dwc_eth_qos_res_data;

	if (emac_bus_scale_vec) {
		pdata->bus_scale_vec = emac_bus_scale_vec;
		pdata->bus_hdl = msm_bus_scale_register_client(pdata->bus_scale_vec);
		if (!pdata->bus_hdl) {
			EMACERR("unable to register bus\n");
			ret = -EIO;
			goto err_bus_reg_failed;
		}
	}

	platform_set_drvdata(pdev, dev);
	pdata->pdev = pdev;
	pdata->dev = dev;
	pdata->tx_queue_cnt = tx_q_count;
	pdata->rx_queue_cnt = rx_q_count;
	pdata->lpi_irq = dwc_eth_qos_res_data.lpi_intr;
	pdata->io_macro_tx_mode_non_id =
		dwc_eth_qos_res_data.io_macro_tx_mode_non_id;
	pdata->io_macro_phy_intf = dwc_eth_qos_res_data.io_macro_phy_intf;
	pdata->emac_reg_base_address =
		dwc_eth_qos_res_data.emac_mem_base;
	pdata->rgmii_reg_base_address =
		dwc_eth_qos_res_data.rgmii_mem_base;

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		if (of_property_read_bool(pdev->dev.of_node,
				"emac-phy-off-suspend")) {
			/* Read emac core version value from dtsi */
			ret = of_property_read_u32(pdev->dev.of_node,
						   "emac-phy-off-suspend",
						   &pdata->current_phy_mode);
			if (ret) {
				EMACDBG(":resource emac-phy-off-suspend! ");
				EMACDBG("not in dtsi\n");
				pdata->current_phy_mode = 0;
			}
		}
	}

#ifdef DWC_ETH_QOS_CONFIG_DEBUGFS
	/* to give prv data to debugfs */
	DWC_ETH_QOS_get_pdata(pdata);
#endif

	/* store emac hw version in pdata*/
	pdata->emac_hw_version_type = dwc_eth_qos_res_data.emac_hw_version_type;

	/* Scale the clocks to 10Mbps speed */
	if (pdata->res_data->early_eth_en) {
		pdata->speed = SPEED_100;
		DWC_ETH_QOS_set_clk_and_bus_config(pdata, SPEED_100);
	}
	else {
		pdata->speed = SPEED_10;
		DWC_ETH_QOS_set_clk_and_bus_config(pdata, SPEED_10);
	}

	DWC_ETH_QOS_set_rgmii_func_clk_en();

	/* issue software reset to device */
	hw_if->exit();
	/* IEMAC: Find and Read the IRQ from DTS */
	dev->irq = dwc_eth_qos_res_data.sbd_intr;
	pdata->phy_irq = dwc_eth_qos_res_data.phy_intr;

	/* Check if IPA is supported */
	if (ipa_offload_en == 1)
		pdata->ipa_enabled = EMAC_IPA_CAPABLE;

#ifdef DWC_ETH_QOS_CONFIG_PGTEST
	pdata->ipa_enabled = 0;
#endif

	EMACDBG("EMAC IPA enabled: %d\n", pdata->ipa_enabled);
	if (pdata->ipa_enabled) {
		pdata->prv_ipa.ipa_ver = ipa_get_hw_type();
		device_init_wakeup(&pdev->dev, 1);
		mutex_init(&pdata->prv_ipa.ipa_lock);
	}

	DWC_ETH_QOS_get_all_hw_features(pdata);
	DWC_ETH_QOS_print_all_hw_features(pdata);

	if (dwc_eth_qos_res_data.is_bit_mask) {

		if (dwc_eth_qos_res_data.bit_mask == EMAC_64_BIT_ADDRESSING ||
			dwc_eth_qos_res_data.bit_mask == EMAC_36_BIT_ADDRESSING)
			dma_bit_mask = dwc_eth_qos_res_data.bit_mask;

		if (dma_set_mask_and_coherent(&pdata->pdev->dev,
			DMA_BIT_MASK(dma_bit_mask))) {
			EMACERR("%d Bit DMA set mask failed\n", dma_bit_mask);
			goto err_dma_set_bit_mask_failed;
		}
	} else {
		/*
		* We are setting 32 DMA bit mask by default
		*/
		if (dma_set_mask_and_coherent(&pdata->pdev->dev,
			DMA_BIT_MASK(dma_bit_mask))) {
			EMACERR("%d Bit DMA set mask failed\n", dma_bit_mask);
			goto err_dma_set_bit_mask_failed;
		}
	}
	EMACDBG("EMAC Bit mask is %d\n", dma_bit_mask);

	/* Get WOL status from device tree */
	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy)
		pdata->en_wol = of_property_read_bool(pdev->dev.of_node,
						      "enable-wol");
	/*Skip ipa autoresume if needed by adding dt entry*/
	pdata->skip_ipa_autoresume = of_property_read_bool(pdev->dev.of_node,
							   "skip-ipa-autoresume");

	ret = of_property_read_u32(pdev->dev.of_node, "ipa-dma-rx-desc-cnt",
		&pdata->prv_ipa.ipa_dma_rx_desc_cnt);
	if (ret < 0) {
		EMACERR("Unable to read ipa_dma_rx_desc_cnt value from device tree\n");
		pdata->prv_ipa.ipa_dma_rx_desc_cnt = IPA_RX_DESC_CNT;
	}

	ret = of_property_read_u32(pdev->dev.of_node, "ipa-dma-tx-desc-cnt",
		&pdata->prv_ipa.ipa_dma_tx_desc_cnt);
	if (ret < 0) {
		EMACERR("Unable to read ipa_dma_tx_desc_cnt value from device tree\n");
		pdata->prv_ipa.ipa_dma_tx_desc_cnt = IPA_TX_DESC_CNT;
	}

	ret = desc_if->alloc_queue_struct(pdata);
	if (ret < 0) {
		dev_alert(&pdev->dev, "ERROR: Unable to alloc Tx/Rx queue\n");
		goto err_out_q_alloc_failed;
	}

	dev->netdev_ops = DWC_ETH_QOS_get_netdev_ops();

	pdata->interface = DWC_ETH_QOS_get_io_macro_phy_interface(pdata);

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy)
		pdata->enable_phy_intr = phy_interrupt_en;

	DWC_ETH_QOS_mac_rec_init(pdata);
	/* Bypass PHYLIB for TBI, RTBI and SGMII interface */
	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		if (pdata->hw_feat.sma_sel == 1) {
			do {
			ret = DWC_ETH_QOS_mdio_register(dev);
				if (ret < 0)
					DWC_ETH_QOS_handle_mac_err(pdata, PHY_DET_ERR, 0);
				i++;
			} while (i < 10 && ret < 0);
			if (ret < 0) {
				dev_alert(&pdev->dev, "MDIO bus (id %d) registration failed\n",
						  pdata->bus_id);
				goto err_out_mdio_reg;
			}
		} else {
			dev_alert(&pdev->dev, "%s: MDIO is not present\n\n", DEV_NAME);
		}
	}

#ifndef DWC_ETH_QOS_CONFIG_PGTEST
	/* enabling and registration of irq with magic wakeup */
	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		if (pdata->hw_feat.mgk_sel == 1) {
			device_set_wakeup_capable(&pdev->dev, 1);
			pdata->wolopts = WAKE_MAGIC;
			enable_irq_wake(dev->irq);
		}
	}

	for (i = 0; i < DWC_ETH_QOS_RX_QUEUE_CNT; i++) {
		struct DWC_ETH_QOS_rx_queue *rx_queue = GET_RX_QUEUE_PTR(i);

		if (pdata->ipa_enabled && i == IPA_DMA_RX_CH)
			 continue;

		netif_napi_add(dev, &rx_queue->napi, DWC_ETH_QOS_poll_mq,
			  (NAPI_PER_QUEUE_POLL_BUDGET * DWC_ETH_QOS_RX_QUEUE_CNT));
	}

	dev->ethtool_ops = DWC_ETH_QOS_get_ethtool_ops(pdata);
	DWC_ETH_QOS_dma_desc_stats_init(pdata);

	if (pdata->hw_feat.tso_en) {
		dev->hw_features = NETIF_F_TSO;
		dev->hw_features |= NETIF_F_TSO6;
#ifdef DWC_ETH_QOS_CONFIG_UFO
		dev->hw_features |= NETIF_F_UFO;
#endif
		dev->hw_features |= NETIF_F_SG;
		dev->hw_features |= NETIF_F_IP_CSUM;
		dev->hw_features |= NETIF_F_IPV6_CSUM;
		EMACDBG("Supports TSO, SG and TX COE\n");
	} else if (pdata->hw_feat.tx_coe_sel) {
		dev->hw_features = NETIF_F_IP_CSUM;
		dev->hw_features |= NETIF_F_IPV6_CSUM;
		EMACDBG("Supports TX COE\n");
	}

	if (pdata->hw_feat.rx_coe_sel) {
		dev->hw_features |= NETIF_F_RXCSUM;
		dev->hw_features |= NETIF_F_LRO;
		EMACDBG("Supports RX COE and LRO\n");
	}
#ifdef DWC_ETH_QOS_ENABLE_VLAN_TAG
	dev->vlan_features |= dev->hw_features;
	dev->hw_features |= NETIF_F_HW_VLAN_CTAG_RX;
	if (pdata->hw_feat.sa_vlan_ins) {
		dev->hw_features |= NETIF_F_HW_VLAN_CTAG_TX;
		EMACDBG("VLAN Feature enabled\n");
	}
	if (pdata->hw_feat.vlan_hash_en) {
		dev->hw_features |= NETIF_F_HW_VLAN_CTAG_FILTER;
		EMACDBG("VLAN HASH Filtering enabled\n");
	}
#endif /* end of DWC_ETH_QOS_ENABLE_VLAN_TAG */
	dev->features |= dev->hw_features;
	pdata->dev_state |= dev->features;

	DWC_ETH_QOS_init_rx_coalesce(pdata);

	if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_2_0 )
		pdata->default_ptp_clock = DWC_ETH_QOS_PTP_CLOCK_57_6;
	else if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_1_2 || dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_3_1)
		pdata->default_ptp_clock = DWC_ETH_QOS_PTP_CLOCK_96;
	else if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_3_2 )
		pdata->default_ptp_clock = DWC_ETH_QOS_PTP_CLOCK_62_5;
	else
		pdata->default_ptp_clock = DWC_ETH_QOS_DEFAULT_PTP_CLOCK;

#ifdef DWC_ETH_QOS_CONFIG_PTP
	DWC_ETH_QOS_ptp_init(pdata);
	/*default ptp clock frequency set to 50Mhz*/
	pdata->ptpclk_freq = pdata->default_ptp_clock;
#endif /* end of DWC_ETH_QOS_CONFIG_PTP */

#endif /* end of DWC_ETH_QOS_CONFIG_PGTEST */

	spin_lock_init(&pdata->lock);
	mutex_init(&pdata->mlock);
	spin_lock_init(&pdata->tx_lock);
	mutex_init(&pdata->pmt_lock);

#ifdef DWC_ETH_QOS_CONFIG_PGTEST
	init_pg_tx_wq(pdata);

	ret = DWC_ETH_QOS_alloc_pg(pdata);
	if (ret < 0) {
		dev_alert(&pdev->dev, "ERROR:Unable to allocate PG memory\n");
		goto err_out_pg_failed;
	}
	dev_alert(&pdev->dev, "\n");
	dev_alert(&pdev->dev, "/*******************************************\n");
	dev_alert(&pdev->dev, "*\n");
	dev_alert(&pdev->dev, "* PACKET GENERATOR MODULE ENABLED IN DRIVER\n");
	dev_alert(&pdev->dev, "*\n");
	dev_alert(&pdev->dev, "*******************************************/\n");
	dev_alert(&pdev->dev, "\n");
#endif /* end of DWC_ETH_QOS_CONFIG_PGTEST */

	ret = register_netdev(dev);
	if (ret) {
		printk(KERN_ALERT "%s: Net device registration failed\n",
			DEV_NAME);
		goto err_out_netdev_failed;
	}

	if (pdata->hw_feat.pcs_sel) {
		netif_carrier_off(dev);
		dev_alert(&pdev->dev, "carrier off till LINK is up\n");
	}

	ret = DWC_ETH_QOS_update_rgmii_tx_drv_strength(pdata);

	if (ret) {
		EMACERR("Update RGMII tx drv strength failed\n");
		goto err_out_netdev_failed;
	}

	if (pdata->emac_hw_version_type == EMAC_HW_v2_3_1) {
		create_pps_interrupt_info_device_node(&pdata->avb_class_a_dev_t,
			&pdata->avb_class_a_cdev, &pdata->avb_class_a_class, AVB_CLASS_A_POLL_DEV_NODE_NAME);

		create_pps_interrupt_info_device_node(&pdata->avb_class_b_dev_t,
			&pdata->avb_class_b_cdev ,&pdata->avb_class_b_class, AVB_CLASS_B_POLL_DEV_NODE_NAME);
	}

	if ((EMAC_HW_v2_0_0 == pdata->emac_hw_version_type)
            || (EMAC_HW_v2_2_0 == pdata->emac_hw_version_type)
            || (EMAC_HW_v2_3_2 == pdata->emac_hw_version_type))
		pdata->disable_ctile_pc = 1;

	if (pdata->disable_ctile_pc && !DWC_ETH_QOS_qmp_mailbox_init(pdata)){
		INIT_WORK(&pdata->qmp_mailbox_work, DWC_ETH_QOS_qmp_mailbox_work);
		queue_work(system_wq, &pdata->qmp_mailbox_work);
	}

	DWC_ETH_QOS_create_debugfs(pdata);
	DWC_ETH_QOS_create_sysfs(pdev);

	pdata->irq_flag = 1;

	if(dwc_eth_qos_res_data.mac2mac_en)
		dwc_eth_qos_res_data.mac2mac_link = -1;

	if (pdata->res_data->early_eth_en) {
		if (pparams.is_valid_ipv4_addr)
			ret = DWC_ETH_QOS_add_ipaddr(pdata);

		if (pparams.is_valid_ipv6_addr) {
			INIT_DELAYED_WORK(&pdata->ipv6_addr_assign_wq, is_ipv6_NW_stack_ready);
			ret = DWC_ETH_QOS_add_ipv6addr(pdata);
			if (ret)
				schedule_delayed_work(&pdata->ipv6_addr_assign_wq, msecs_to_jiffies(1000));
		}

	}

	DWC_ETH_QOS_create_emac_rec_device_node(&pdata->emac_rec_dev_t,
						&pdata->emac_rec_cdev,
						&pdata->emac_rec_class,
						"emac_rec");

	if (DWC_ETH_QOS_init_panic_notifier(pdata))
                atomic_notifier_chain_register(&panic_notifier_list,
                                               &DWC_ETH_QOS_panic_blk);

	ret = DWC_ETH_QOS_initialize_healthmonitor(pdata);
	if (ret)
		EMACERR("Failed to initialize health_monitor: %d\n", ret);

	EMACDBG("<-- DWC_ETH_QOS_configure_netdevice\n");

	return 0;

 err_out_netdev_failed:
#ifdef DWC_ETH_QOS_CONFIG_PTP
	DWC_ETH_QOS_ptp_remove(pdata);
#endif /* end of DWC_ETH_QOS_CONFIG_PTP */

#ifdef DWC_ETH_QOS_CONFIG_PGTEST
	DWC_ETH_QOS_free_pg(pdata);
 err_out_pg_failed:
#endif
	if (pdata->hw_feat.sma_sel == 1) {
		if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy)
			DWC_ETH_QOS_mdio_unregister(dev);
	}

 err_out_mdio_reg:
	desc_if->free_queue_struct(pdata);

 err_dma_set_bit_mask_failed:
 err_out_q_alloc_failed:
	platform_set_drvdata(pdev, NULL);

 err_bus_reg_failed:
	if (pdata->bus_hdl) {
		msm_bus_scale_unregister_client(pdata->bus_hdl);
		emac_bus_scale_vec = NULL;
		pdata->bus_scale_vec = NULL;
	}

	gDWC_ETH_QOS_prv_data = NULL;
	atomic_notifier_chain_unregister(&panic_notifier_list,
			&DWC_ETH_QOS_panic_blk);
	free_netdev(dev);

 err_out_dev_failed:
	EMACERR("<-- DWC_ETH_QOS_configure_netdevice\n");
	return ret;
}

static void emac_emb_smmu_exit(void)
{
	if (emac_emb_smmu_ctx.valid) {
		if (emac_emb_smmu_ctx.smmu_pdev)
			arm_iommu_detach_device(&emac_emb_smmu_ctx.smmu_pdev->dev);
		if (emac_emb_smmu_ctx.mapping)
			arm_iommu_release_mapping(emac_emb_smmu_ctx.mapping);
		emac_emb_smmu_ctx.valid = false;
		emac_emb_smmu_ctx.mapping = NULL;
		emac_emb_smmu_ctx.pdev_master = NULL;
		emac_emb_smmu_ctx.smmu_pdev = NULL;
		EMACDBG("Detach and release iommu mapping\n");
	}
}

static int emac_emb_smmu_cb_probe(struct platform_device *pdev)
{
	int result;
	u32 iova_ap_mapping[2];
	struct device *dev = &pdev->dev;
	int atomic_ctx = 1;
	int fast = 1;
	int bypass = 1;

	EMACDBG("EMAC EMB SMMU CB probe: smmu pdev=%p\n", pdev);

	result = of_property_read_u32_array(dev->of_node, "qcom,iova-mapping",
		iova_ap_mapping, 2);
	if (result) {
		EMACERR("Failed to read EMB start/size iova addresses\n");
		return result;
	}
	emac_emb_smmu_ctx.va_start = iova_ap_mapping[0];
	emac_emb_smmu_ctx.va_size = iova_ap_mapping[1];
	emac_emb_smmu_ctx.va_end =
		emac_emb_smmu_ctx.va_start + emac_emb_smmu_ctx.va_size;
	EMACDBG("EMB va_start=0x%x va_size=0x%x\n",
			emac_emb_smmu_ctx.va_start, emac_emb_smmu_ctx.va_size);

	emac_emb_smmu_ctx.smmu_pdev = pdev;

	if (dma_set_mask(dev, DMA_BIT_MASK(32)) ||
		dma_set_coherent_mask(dev, DMA_BIT_MASK(32))) {
		EMACERR("DMA set 32bit mask failed\n");
		return -EOPNOTSUPP;
	}

	emac_emb_smmu_ctx.mapping = arm_iommu_create_mapping(dev->bus,
			emac_emb_smmu_ctx.va_start,emac_emb_smmu_ctx.va_size);
	if (IS_ERR_OR_NULL(emac_emb_smmu_ctx.mapping)) {
		EMACDBG("Fail to create mapping\n");
		/* assume this failure is because iommu driver is not ready */
		return -EPROBE_DEFER;
	}
	EMACDBG("Successfully Created SMMU mapping\n");
	emac_emb_smmu_ctx.valid = true;

	if (of_property_read_bool(dev->of_node, "qcom,smmu-s1-bypass")) {
		if (iommu_domain_set_attr(emac_emb_smmu_ctx.mapping->domain,
					DOMAIN_ATTR_S1_BYPASS,
					&bypass)) {
			EMACERR("Couldn't set SMMU S1 bypass\n");
			result = -EIO;
			goto err_smmu_probe;
		}
		EMACDBG("SMMU S1 BYPASS set\n");
	} else {
		if (iommu_domain_set_attr(emac_emb_smmu_ctx.mapping->domain,
					DOMAIN_ATTR_ATOMIC,
					&atomic_ctx)) {
			EMACERR("Couldn't set SMMU domain as atomic\n");
			result = -EIO;
			goto err_smmu_probe;
		}
		EMACDBG("SMMU atomic set\n");
		if (iommu_domain_set_attr(emac_emb_smmu_ctx.mapping->domain,
					DOMAIN_ATTR_FAST,
					&fast)) {
			EMACERR("Couldn't set FAST SMMU\n");
			result = -EIO;
			goto err_smmu_probe;
		}
		EMACDBG("SMMU fast map set\n");
	}

	result = arm_iommu_attach_device(&emac_emb_smmu_ctx.smmu_pdev->dev,
						emac_emb_smmu_ctx.mapping);
	if (result) {
		EMACERR("couldn't attach to IOMMU ret=%d\n", result);
		goto err_smmu_probe;
	}

	emac_emb_smmu_ctx.iommu_domain =
		iommu_get_domain_for_dev(&emac_emb_smmu_ctx.smmu_pdev->dev);

	EMACDBG("Successfully attached to IOMMU\n");
	if (emac_emb_smmu_ctx.pdev_master) {
		result = DWC_ETH_QOS_configure_netdevice(emac_emb_smmu_ctx.pdev_master);
		if (result)
			emac_emb_smmu_exit();
		goto smmu_probe_done;
	}

err_smmu_probe:
	if (emac_emb_smmu_ctx.mapping)
		arm_iommu_release_mapping(emac_emb_smmu_ctx.mapping);
	emac_emb_smmu_ctx.valid = false;

smmu_probe_done:
	emac_emb_smmu_ctx.ret = result;
	return result;
}

/*!
 * \brief API to initialize the device.
 *
 * \details This probing function gets called (during execution of
 * platform_register_driver() for already existing devices or later if a
 * new device gets inserted) for all PCI devices which match the ID table
 * and are not "owned" by the other drivers yet. This function gets passed
 * a "struct platform_devic *" for each device whose entry in the ID table
 * matches the device. The probe function returns zero when the driver
 * chooses to take "ownership" of the device or an error code
 * (negative number) otherwise.
 * The probe function always gets called from process context, so it can sleep.
 *
 * \param[in] pdev - pointer to platform_dev structure.
 * \param[in] id   - pointer to table of device ID/ID's the driver is inerested.
 *
 * \return integer
 *
 * \retval 0 on success & -ve number on failure.
 */
static int DWC_ETH_QOS_probe(struct platform_device *pdev)
{
	int ret = 0;
	unsigned int data;

	if (of_device_is_compatible(pdev->dev.of_node, "qcom,emac-smmu-embedded"))
		return emac_emb_smmu_cb_probe(pdev);
#if defined(DWC_ETH_QOS_BUILTIN) && defined(CONFIG_MSM_BOOT_TIME_MARKER)
	place_marker("M - Ethernet probe start");
#endif
	EMACKPI("M - Ethernet probe start");

	ret = DWC_ETH_QOS_get_dts_config(pdev);
	if (ret)
		goto err_out_map_failed;

	if (dwc_eth_qos_res_data.is_pinctrl_names)
		DWC_ETH_QOS_configure_gpio_pins(pdev);

	ret = DWC_ETH_QOS_ioremap();
	if (ret)
		goto err_out_map_failed;

	ret = DWC_ETH_QOS_init_regulators(&pdev->dev);
	if (ret)
		goto err_out_power_failed;

	ret = DWC_ETH_QOS_init_gpios(&pdev->dev);
	if (ret)
		goto err_out_gpio_failed;

	ret = DWC_ETH_QOS_get_clks(&pdev->dev);
	if (ret)
		goto err_get_clk_failed;

	if (!of_property_read_bool(pdev->dev.of_node, "emac-core-version")) {
		EMAC_I0_EMAC_CORE_HW_VERSION_RGRD(data);
		EMACDBG("Read emac-core-version from register 0x%x\n", data);

		if (EMAC_HW_v2_3_2_RG == data)
			dwc_eth_qos_res_data.emac_hw_version_type = EMAC_HW_v2_3_2;

		EMACDBG("Set emac-core-version local to 0x%x\n", dwc_eth_qos_res_data.emac_hw_version_type);
	}

	if (of_property_read_bool(pdev->dev.of_node, "qcom,arm-smmu")) {
		emac_emb_smmu_ctx.pdev_master = pdev;
		EMACDBG("<-- DWC_ETH_QOS_probe SMMU enabled\n");
		ret = of_platform_populate(pdev->dev.of_node,
					DWC_ETH_QOS_plat_drv_match, NULL, &pdev->dev);
		if (ret) {
			EMACERR("Failed to populate EMAC platform\n");
			goto err_out_dev_failed;
		}
		if (emac_emb_smmu_ctx.ret) {
			EMACERR("smmu probe failed: %d\n", emac_emb_smmu_ctx.ret);
			of_platform_depopulate(&pdev->dev);
			ret = emac_emb_smmu_ctx.ret;
			emac_emb_smmu_ctx.ret = 0;
			goto err_out_dev_failed;
		}
	} else {
		ret = DWC_ETH_QOS_configure_netdevice(pdev);
		if (ret)
			goto err_out_dev_failed;
	}

	EMACDBG("<-- DWC_ETH_QOS_probe\n");

#if defined DWC_ETH_QOS_BUILTIN && defined CONFIG_MSM_BOOT_TIME_MARKER
	place_marker("M - Ethernet probe end");
#endif

	return ret;

 err_out_dev_failed:
	DWC_ETH_QOS_disable_clks(&pdev->dev);

 err_get_clk_failed:
	DWC_ETH_QOS_free_gpios();

 err_out_gpio_failed:
	DWC_ETH_QOS_disable_regulators();

 err_out_power_failed:
	iounmap((void __iomem *)dwc_eth_qos_base_addr);
	iounmap((void __iomem *)dwc_rgmii_io_csr_base_addr);

 err_out_map_failed:
	EMACERR("<-- DWC_ETH_QOS_probe\n");
	return ret;
}

/*!
 * \brief API to release all the resources from the driver.
 *
 * \details The remove function gets called whenever a device being handled
 * by this driver is removed (either during deregistration of the driver or
 * when it is manually pulled out of a hot-pluggable slot). This function
 * should reverse operations performed at probe time. The remove function
 * always gets called from process context, so it can sleep.
 *
 * \param[in] pdev - pointer to platform_device structure.
 *
 * \return void
 */

int DWC_ETH_QOS_remove(struct platform_device *pdev)
{
	struct net_device *dev;
	struct DWC_ETH_QOS_prv_data *pdata;
	struct desc_if_struct *desc_if;
	int qinx;

	EMACDBG("--> DWC_ETH_QOS_remove\n");

	if (!pdev) {
		EMACERR("<-- DWC_ETH_QOS_remove\n");
		return -ENODEV;
	}

	if (of_device_is_compatible(pdev->dev.of_node, "qcom,emac-smmu-embedded")) {
		EMACDBG("<-- DWC_ETH_QOS_remove\n");
		return 0;
	}

	dev = platform_get_drvdata(pdev);
	if (!dev) {
		EMACERR("<-- DWC_ETH_QOS_remove\n");
		return -ENODEV;
	}
	pdata = netdev_priv(dev);
	if (!pdata) {
		EMACERR("<-- DWC_ETH_QOS_remove\n");
		return -1;
	}
	desc_if = &pdata->desc_if;
	if (!desc_if) {
		EMACERR("<-- DWC_ETH_QOS_remove\n");
		return -1;
	}

	DWC_ETH_QOS_cleanup_debugfs(pdata);
	DWC_ETH_QOS_remove_sysfs(pdev);

	if (pdata->emac_hw_version_type == EMAC_HW_v2_3_1)
		remove_pps_interrupt_info_device_node(pdata);

#ifdef PER_CH_INT
	DWC_ETH_QOS_deregister_per_ch_intr(pdata);
#endif
	if (pdata->irq_number != 0) {
		free_irq(pdata->irq_number, pdata);
		pdata->irq_number = 0;
	}

	if (pdata->phy_irq != 0) {
		free_irq(pdata->phy_irq, pdata);
		pdata->phy_irq = 0;
	}

	if (pdata->phy_intr_en)
		cancel_work_sync(&pdata->emac_phy_work);

	if (dwc_eth_qos_res_data.emac_hw_version_type == EMAC_HW_v2_3_1) {
		if (dwc_eth_qos_res_data.ptp_pps_avb_class_a_irq != 0 && pdata->en_ptp_pps_avb_class_a_irq) {
			free_irq(dwc_eth_qos_res_data.ptp_pps_avb_class_a_irq, pdata);
			dwc_eth_qos_res_data.ptp_pps_avb_class_a_irq = 0;
			pdata->en_ptp_pps_avb_class_a_irq = false;
		}
		if (dwc_eth_qos_res_data.ptp_pps_avb_class_b_irq != 0 && pdata->en_ptp_pps_avb_class_b_irq) {
			free_irq(dwc_eth_qos_res_data.ptp_pps_avb_class_b_irq, pdata);
			dwc_eth_qos_res_data.ptp_pps_avb_class_b_irq = 0;
			pdata->en_ptp_pps_avb_class_b_irq = false;
		}
	}

	DWC_ETH_QOS_remove_emac_rec_device_node(pdata);

	if (!dwc_eth_qos_res_data.ext_phy && pdata->hw_feat.sma_sel == 1)
		DWC_ETH_QOS_mdio_unregister(dev);

#ifdef DWC_ETH_QOS_CONFIG_PTP
	DWC_ETH_QOS_ptp_remove(pdata);
#endif /* end of DWC_ETH_QOS_CONFIG_PTP */

	unregister_netdev(dev);

	/* If NAPI is enabled, delete any references to NAPI struct. */
	for (qinx = 0; qinx < DWC_ETH_QOS_RX_QUEUE_CNT; qinx++) {
		if (pdata->ipa_enabled && (qinx == IPA_DMA_RX_CH))
			continue;
		netif_napi_del(&pdata->rx_queue[qinx].napi);
	}

#ifdef DWC_ETH_QOS_CONFIG_PGTEST
	DWC_ETH_QOS_free_pg(pdata);
#endif /* end of DWC_ETH_QOS_CONFIG_PGTEST */

	desc_if->free_queue_struct(pdata);

	gDWC_ETH_QOS_prv_data = NULL;
	atomic_notifier_chain_unregister(&panic_notifier_list,
			&DWC_ETH_QOS_panic_blk);

	emac_emb_smmu_exit();

	DWC_ETH_QOS_set_clk_and_bus_config(pdata, 0);

	if (pdata->bus_hdl){
		msm_bus_scale_unregister_client(pdata->bus_hdl);
		pdata->bus_hdl = 0;
	}

	DWC_ETH_QOS_cleanup_healthmonitor(pdata);

	free_netdev(dev);

	platform_set_drvdata(pdev, NULL);

	DWC_ETH_QOS_disable_clks(&pdev->dev);
	DWC_ETH_QOS_disable_ptp_clk(&pdev->dev);
	DWC_ETH_QOS_disable_regulators();
	if(!dwc_eth_qos_res_data.ext_phy)
		DWC_ETH_QOS_free_gpios();
	DWC_ETH_QOS_iounmap();

	EMACDBG("<-- DWC_ETH_QOS_remove\n");

	return 0;
}

int DWC_ETH_QOS_remove_sysfs(struct platform_device *pdev)
{
	struct net_device *netdev;

	netdev = platform_get_drvdata(pdev);
	if (!netdev) {
		EMACDBG("netdev is NULL\n");
		return -EINVAL;
	}

	sysfs_remove_file(&netdev->dev.kobj,
			  &dev_attr_phy_off.attr);
	EMACDBG("phy_off sysfs node removed successfully\n");

	sysfs_remove_file(&netdev->dev.kobj,
			  &dev_attr_loopback_enable_mode.attr);
	EMACDBG("loopback_enable_mode sysfs node removed successfully\n");

	if(dwc_eth_qos_res_data.ext_phy) {
		sysfs_remove_file(&netdev->dev.kobj,
					  &dev_attr_ext_phy_link_status.attr);

			EMACINFO("ext_phy_link_status sysfs node removed\n");
	}
	return 0;
}

int DWC_ETH_QOS_create_sysfs(struct platform_device *pdev)
{
	struct net_device *netdev;
	int ret = 0;
	EMACDBG("ENTER SYSFS CREATE");

	netdev = platform_get_drvdata(pdev);
	if (!netdev) {
		EMACDBG("netdev is NULL\n");
		return -EINVAL;
	}

	if(!dwc_eth_qos_res_data.mac2mac_en && !dwc_eth_qos_res_data.ext_phy) {
		ret = sysfs_create_file(&netdev->dev.kobj,
						&dev_attr_phy_off.attr);
		if (ret) {
			EMACDBG("unable to create phy_off sysfs node\n");
			goto fail;
		}
		EMACDBG("phy_off sysfs node created successfully\n");
	}

	ret = sysfs_create_file(&netdev->dev.kobj,
					&dev_attr_loopback_enable_mode.attr);
	if (ret) {
		EMACDBG("unable to create loopback_enable_mode sysfs node\n");
		goto fail;
	}
	EMACDBG("loopback_enable_mode sysfs node created successfully\n");

	if(dwc_eth_qos_res_data.ext_phy) {
		ret = sysfs_create_file(&netdev->dev.kobj,
					&dev_attr_ext_phy_link_status.attr);
		if (ret) {
			EMACERR("unable to create ext_phy_link_status sysfs node\n");
			goto fail;
		}
		EMACERR("ext_phy_link_status sysfs node created successfully\n");
	}

	return ret;

fail:
	return DWC_ETH_QOS_remove_sysfs(pdev);
}

static void DWC_ETH_QOS_shutdown(struct platform_device *pdev)
{
	pr_info("qcom-emac-dwc-eqos: DWC_ETH_QOS_shutdown\n");
}

#ifdef CONFIG_PM

/*!
 * \brief Routine to put the device in suspend mode
 *
 * \details This function gets called by PCI core when the device is being
 * suspended. The suspended state is passed as input argument to it.
 * Following operations are performed in this function,
 * - stop the phy.
 * - detach the device from stack.
 * - stop the queue.
 * - Disable napi.
 * - Stop DMA TX and RX process.
 * - Enable power down mode using PMT module or disable MAC TX and RX process.
 * - Save the pci state.
 *
 * \param[in] pdev – pointer to pci device structure.
 * \param[in] state – suspend state of device.
 *
 * \return int
 *
 * \retval 0
 */

static INT DWC_ETH_QOS_suspend(struct platform_device *pdev, pm_message_t state)
{
	struct net_device *dev = platform_get_drvdata(pdev);
	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(dev);
	struct hw_if_struct *hw_if = &pdata->hw_if;
	INT ret, pmt_flags = 0;
	unsigned int rwk_filter_values[] = {
		/* for filter 0 CRC is computed on 0 - 7 bytes from offset */
		0x000000ff,

		/* for filter 1 CRC is computed on 0 - 7 bytes from offset */
		0x000000ff,

		/* for filter 2 CRC is computed on 0 - 7 bytes from offset */
		0x000000ff,

		/* for filter 3 CRC is computed on 0 - 31 bytes from offset */
		0x000000ff,

		/* filter 0, 1 independently enabled and would apply for
		 * unicast packet only filter 3, 2 combined as,
		 * "Filter-3 pattern AND NOT Filter-2 pattern"
		 */
		0x03050101,

		/* filter 3, 2, 1 and 0 offset is 50, 58, 66, 74 bytes
		 * from start
		 */
		0x4a423a32,

		/* pattern for filter 1 and 0, "0x55", "11", repeated 8 times */
		0xe7b77eed,

		/* pattern for filter 3 and 4, "0x44", "33", repeated 8 times */
		0x9b8a5506,
	};

	if (of_device_is_compatible(pdev->dev.of_node, "qcom,emac-smmu-embedded")) {
		EMACDBG("<--DWC_ETH_QOS_suspend smmu return\n");
		return 0;
	}

	EMACKPI("M - Ethernet suspend start");

	if (pdata->ipa_enabled && pdata->prv_ipa.ipa_offload_conn) {
		pdata->power_down_type |= DWC_ETH_QOS_EMAC_INTR_WAKEUP;
		enable_irq_wake(pdata->irq_number);

		return 0;
	}

	if (!dev || !netif_running(dev)) {
		return -EINVAL;
	}

	if (pdata->hw_feat.rwk_sel && (pdata->wolopts & WAKE_UCAST)) {
		pmt_flags |= DWC_ETH_QOS_REMOTE_WAKEUP;
		hw_if->configure_rwk_filter(rwk_filter_values, 8);
	}

	if (pdata->hw_feat.mgk_sel && (pdata->wolopts & WAKE_MAGIC))
		pmt_flags |= DWC_ETH_QOS_MAGIC_WAKEUP;

	ret = DWC_ETH_QOS_powerdown(dev, pmt_flags, DWC_ETH_QOS_DRIVER_CONTEXT);

	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (pdata->current_phy_mode == DISABLE_PHY_AT_SUSPEND_ONLY ||
		    pdata->current_phy_mode == DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
			if (pdata->phydev && pdata->phydev->autoneg == AUTONEG_DISABLE) {
				pdata->backup_autoneg = pdata->phydev->autoneg;
				DWC_ETH_QOS_mdio_read_direct(pdata,
							     pdata->phyaddr,
							     MII_BMCR, &pdata->backup_bmcr);
			} else {
				pdata->backup_autoneg = AUTONEG_ENABLE;
			}
		}
	}

	DWC_ETH_QOS_suspend_clks(pdata);

	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (pdata->current_phy_mode == DISABLE_PHY_AT_SUSPEND_ONLY ||
		    pdata->current_phy_mode == DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
			EMACDBG("disable phy at suspend\n");
			DWC_ETH_QOS_phy_power_off(pdata);
		}
	}

	if(dwc_eth_qos_res_data.ext_phy) {
		sysfs_remove_file(&dev->dev.kobj,
				  &dev_attr_ext_phy_link_status.attr);

		EMACDBG("ext_phy_link_status sysfs node removed\n");
	}

	pdata->print_kpi = 0;
	EMACKPI("M - Ethernet suspend end");
	EMACDBG("<--DWC_ETH_QOS_suspend ret = %d\n", ret);
	return ret;
}

/*!
 * \brief Routine to resume device operation
 *
 * \details This function gets called by PCI core when the device is being
 * resumed. It is always called after suspend has been called. These function
 * reverse operations performed at suspend time. Following operations are
 * performed in this function,
 * - restores the saved pci power state.
 * - Wakeup the device using PMT module if supported.
 * - Starts the phy.
 * - Enable MAC and DMA TX and RX process.
 * - Attach the device to stack.
 * - Enable napi.
 * - Starts the queue.
 *
 * \param[in] pdev – pointer to pci device structure.
 *
 * \return int
 *
 * \retval 0
 */

static INT DWC_ETH_QOS_resume(struct platform_device *pdev)
{
	struct net_device *dev = platform_get_drvdata(pdev);
	struct DWC_ETH_QOS_prv_data *pdata = netdev_priv(dev);
	INT ret;

	if (of_device_is_compatible(pdev->dev.of_node, "qcom,emac-smmu-embedded"))
		return 0;

	EMACKPI("M - Ethernet resume start");

	if (!dev || !netif_running(dev)) {
		EMACERR("<--DWC_ETH_QOS_dev_resume not possible\n");
		return -EINVAL;
	}

	if (pdata->ipa_enabled && pdata->prv_ipa.ipa_offload_conn) {
		if (pdata->power_down_type & DWC_ETH_QOS_EMAC_INTR_WAKEUP) {
			disable_irq_wake(pdata->irq_number);
			pdata->power_down_type &= ~DWC_ETH_QOS_EMAC_INTR_WAKEUP;
		}

		return 0;
	}

	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (pdata->current_phy_mode == DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
			EMACDBG("enable phy at resume\n");
			DWC_ETH_QOS_phy_power_on(pdata);
		}
	}

	DWC_ETH_QOS_resume_clks(pdata);

	if(!dwc_eth_qos_res_data.mac2mac_en) {
		if (pdata->current_phy_mode == DISABLE_PHY_SUSPEND_ENABLE_RESUME) {
			EMACDBG("reset phy after clock\n");
			DWC_ETH_QOS_reset_phy_enable_interrupt(pdata);
			if (pdata->backup_autoneg == AUTONEG_DISABLE) {
				if (pdata->phydev) {
					pdata->phydev->autoneg = pdata->backup_autoneg;
					phy_write(pdata->phydev,
						  MII_BMCR,
						  pdata->backup_bmcr);
				} else {
					EMACDBG("Phy dev is NULL\n");
				}
			}
		}
	}

	ret = DWC_ETH_QOS_powerup(dev, DWC_ETH_QOS_DRIVER_CONTEXT);

	if (pdata->ipa_enabled && !pdata->skip_ipa_autoresume)
		DWC_ETH_QOS_ipa_offload_event_handler(pdata, EV_DPM_RESUME);

	if(dwc_eth_qos_res_data.mac2mac_en) {
		DWC_ETH_QOS_mac2mac_adjust_link(dwc_eth_qos_res_data.mac2mac_rgmii_speed, pdata);
		dwc_eth_qos_res_data.mac2mac_link = 1;
		netif_carrier_on(dev);
	}

	if(dwc_eth_qos_res_data.ext_phy) {
		ret = sysfs_create_file(&dev->dev.kobj,
					&dev_attr_ext_phy_link_status.attr);
		if (ret) {
			EMACERR("unable to create ext_phy_link_status sysfs node\n");
		} else
			EMACDBG("ext_phy_link_status sysfs node created successfully\n");
	}

	EMACKPI("M - Ethernet resume end");

	return ret;
}

#endif /* CONFIG_PM */

static struct platform_driver DWC_ETH_QOS_plat_drv = {
	.probe = DWC_ETH_QOS_probe,
	.remove = DWC_ETH_QOS_remove,
	.shutdown = DWC_ETH_QOS_shutdown,
#ifdef CONFIG_PM
	.suspend = DWC_ETH_QOS_suspend,
	.resume = DWC_ETH_QOS_resume,
#endif
	.driver = {
		.name = DRV_NAME,
		.owner = THIS_MODULE,
		.of_match_table = DWC_ETH_QOS_plat_drv_match,
	},
};

/*!
 * \brief API to register the driver.
 *
 * \details This is the first function called when the driver is loaded.
 * It register the driver with PCI sub-system
 *
 * \return void.
 */

static int DWC_ETH_QOS_init_module(void)
{
	INT ret = 0;

	EMACDBG("-->DWC_ETH_QOS_init_module\n");

	ret = platform_driver_register(&DWC_ETH_QOS_plat_drv);
	if (ret < 0) {
		pr_err("qcom-emac-dwc-eqos: Driver registration failed");
		return ret;
	}

	ipc_emac_log_ctxt = ipc_log_context_create(IPCLOG_STATE_PAGES,"emac", 0);
	if (!ipc_emac_log_ctxt)
		EMACERR("Error creating logging context for emac\n");
	else
		EMACDBG("IPC logging has been enabled for emac\n");

#ifdef DWC_ETH_QOS_CONFIG_DEBUGFS
	create_debug_files();
#endif

	EMACDBG("<--DWC_ETH_QOS_init_module\n");

	return ret;
}

/*!
 * \brief API to unregister the driver.
 *
 * \details This is the first function called when the driver is removed.
 * It unregister the driver from PCI sub-system
 *
 * \return void.
 */

static void __exit DWC_ETH_QOS_exit_module(void)
{
	DBGPR("-->DWC_ETH_QOS_exit_module\n");

#ifdef DWC_ETH_QOS_CONFIG_DEBUGFS
	remove_debug_files();
#endif

	platform_driver_unregister(&DWC_ETH_QOS_plat_drv);

	if (ipc_emac_log_ctxt != NULL)
		ipc_log_context_destroy(ipc_emac_log_ctxt);

	if (ipc_emac_log_ctxt_low != NULL)
		ipc_log_context_destroy(ipc_emac_log_ctxt_low);

	ipc_emac_log_ctxt = NULL;
	ipc_emac_log_ctxt_low = NULL;

	DBGPR("<--DWC_ETH_QOS_exit_module\n");
}

/*!
 * \brief Macro to register the driver registration function.
 *
 * \details A module always begin with either the init_module or the function
 * you specify with module_init call. This is the entry function for modules;
 * it tells the kernel what functionality the module provides and sets up the
 * kernel to run the module's functions when they're needed. Once it does this,
 * entry function returns and the module does nothing until the kernel wants
 * to do something with the code that the module provides.
 */
module_init(DWC_ETH_QOS_init_module);

/*!
 * \brief Macro to register the driver un-registration function.
 *
 * \details All modules end by calling either cleanup_module or the function
 * you specify with the module_exit call. This is the exit function for modules;
 * it undoes whatever entry function did. It unregisters the functionality
 * that the entry function registered.
 */
module_exit(DWC_ETH_QOS_exit_module);

/*!
 * \brief Macro to declare the module author.
 *
 * \details This macro is used to declare the module's authore.
 */
MODULE_AUTHOR("Synopsys India Pvt Ltd");

/*!
 * \brief Macro to describe what the module does.
 *
 * \details This macro is used to describe what the module does.
 */
MODULE_DESCRIPTION("DWC_ETH_QOS Driver");

/*!
 * \brief Macro to describe the module license.
 *
 * \details This macro is used to describe the module license.
 */
MODULE_LICENSE("GPL");
