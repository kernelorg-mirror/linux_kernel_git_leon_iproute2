/*
 * dev.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"

static int dev_help(struct rdma *rd)
{
	pr_out("Usage: %s dev show [DEV]\n", rd->filename);
	return 0;
}

static const char *dev_caps[64] = {
	"RESIZE_MAX_WR",
	"BAD_PKEY_CNTR",
	"BAD_QKEY_CNTR",
	"RAW_MULTI",
	"AUTO_PATH_MIG",
	"CHANGE_PHY_PORT",
	"UD_AV_PORT_ENFORCE",
	"CURR_QP_STATE_MOD",
	"SHUTDOWN_PORT",
	"INIT_TYPE",
	"PORT_ACTIVE_EVENT",
	"SYS_IMAGE_GUID",
	"RC_RNR_NAK_GEN",
	"SRQ_RESIZE",
	"N_NOTIFY_CQ",
	"LOCAL_DMA_LKEY",
	"RESERVED",
	"MEM_WINDOW",
	"UD_IP_CSUM",
	"UD_TSO",
	"XRC",
	"MEM_MGT_EXTENSIONS",
	"BLOCK_MULTICAST_LOOPBACK",
	"MEM_WINDOW_TYPE_2A",
	"MEM_WINDOW_TYPE_2B",
	"RC_IP_CSUM",
	"RAW_IP_CSUM",
	"CROSS_CHANNEL",
	"MANAGED_FLOW_STEERING",
	"SIGNATURE_HANDOVER",
	"ON_DEMAND_PAGING",
	"SG_GAPS_REG",
	"VIRTUAL_FUNCTION",
	"RAW_SCATTER_FCS",
	"RDMA_NETDEV_OPA_VNIC",
};

static int dev_print_caps(struct rdma *rd)
{
	struct dev_map *dev_map = rd->dev_map_curr;
	uint64_t caps = dev_map->caps;
	bool found = false;
	uint32_t idx;

	pr_out("    caps: <");
	for (idx = 0; idx < 64; idx++) {
		if (caps & 0x1) {
			pr_out("%s", dev_caps[idx]?dev_caps[idx]:"UNKNONW");
			if (caps >> 0x1)
				pr_out(", ");
			found = true;
		}
		caps >>= 0x1;
	}
	if(!found)
		pr_out("NONE");

	pr_out(">\n");
	return 0;
}

static int dev_no_args(struct rdma *rd)
{
	struct dev_map *dev_map = rd->dev_map_curr;

	pr_out("%u: %s: ", dev_map->idx, dev_map->dev_name);
	if (strlen(dev_map->fw_version) < 1)
		/*
		 * if no FW, the return string from RDMA netlink is "\0"
		 */
		pr_out("fw NONE\n");
	else
		pr_out("fw %s\n", dev_map->fw_version);
	return dev_print_caps(rd);
}

static int dev_one_show(struct rdma *rd)
{
	const struct rdma_cmd cmds[] = {
		{ NULL,		dev_no_args},
		{ 0 }
	};

	return rdma_exec_cmd(rd, cmds, "parameter");

}

static int dev_show(struct rdma *rd)
{
	struct dev_map *dev_map;
	int ret = 0;

	if (rd_no_arg(rd)) {
		list_for_each_entry(dev_map, &rd->dev_map_list, list) {
			rd->dev_map_curr = dev_map;
			ret = dev_one_show(rd);
			if (ret)
				return ret;
		}

	}
	else {
		rd->dev_map_curr = dev_map_lookup(rd, false);
		if (!rd->dev_map_curr) {
			pr_err("Wrong device name\n");
			return -ENOENT;
		}
		rd_arg_inc(rd);
		ret = dev_one_show(rd);
	}
	return ret;
}

int cmd_dev(struct rdma *rd)
{
	const struct rdma_cmd cmds[] = {
		{ NULL,		dev_show },
		{ "show",	dev_show },
		{ "list",	dev_show },
		{ "help",	dev_help },
		{ 0 }
	};

	return rdma_exec_cmd(rd, cmds, "dev command");
}
