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
	pr_out("       %s dev show DEV caps\n", rd->filename);

	/*
	 * Example of set command:
	 * pr_out("       %s dev set DEV [ node_desc { DESCRIPTION } ]\n", rd->filename);
	 */
	return 0;
}

static const char *dev_caps[64] = {
	"DEVICE_RESIZE_MAX_WR",
	"DEVICE_BAD_PKEY_CNTR",
	"DEVICE_BAD_QKEY_CNTR",
	"DEVICE_RAW_MULTI",
	"DEVICE_AUTO_PATH_MIG",
	"DEVICE_CHANGE_PHY_PORT",
	"DEVICE_UD_AV_PORT_ENFORCE",
	"DEVICE_CURR_QP_STATE_MOD",
	"DEVICE_SHUTDOWN_PORT",
	"DEVICE_INIT_TYPE",
	"DEVICE_PORT_ACTIVE_EVENT",
	"DEVICE_SYS_IMAGE_GUID",
	"DEVICE_RC_RNR_NAK_GEN",
	"DEVICE_SRQ_RESIZE",
	"DEVICE_N_NOTIFY_CQ",
	"DEVICE_LOCAL_DMA_LKEY",
	"DEVICE_RESERVED",
	"DEVICE_MEM_WINDOW",
	"DEVICE_UD_IP_CSUM",
	"DEVICE_UD_TSO",
	"DEVICE_XRC",
	"DEVICE_MEM_MGT_EXTENSIONS",
	"DEVICE_BLOCK_MULTICAST_LOOPBACK",
	"DEVICE_MEM_WINDOW_TYPE_2A",
	"DEVICE_MEM_WINDOW_TYPE_2B",
	"DEVICE_RC_IP_CSUM",
	"DEVICE_RAW_IP_CSUM",
	"DEVICE_CROSS_CHANNEL",
	"DEVICE_MANAGED_FLOW_STEERING",
	"DEVICE_SIGNATURE_HANDOVER",
	"DEVICE_ON_DEMAND_PAGING",
	"DEVICE_SG_GAPS_REG",
	"DEVICE_VIRTUAL_FUNCTION",
	"DEVICE_RAW_SCATTER_FCS",
	"DEVICE_RDMA_NETDEV_OPA_VNIC",
};

static int dev_print_caps(struct rdma *rd)
{
	struct dev_map *dev_map = rd->dev_map_curr;
	uint64_t caps = dev_map->caps;
	uint32_t idx;

	pr_out("%u: %s: ", dev_map->idx, dev_map->dev_name);
	pr_out("caps 0x%" PRIx64 "\n", dev_map->caps);
	pr_out("Bit\tDescription\n");
	pr_out("------------------------------------------\n");
	for (idx = 0; idx < 64; idx++) {
		if (caps & 0x1)
			pr_out(" %02u\t%s\n", idx, dev_caps[idx]?dev_caps[idx]:"UNKNONW");
		caps >>= 0x1;
	}
	return 0;
}

static int dev_no_args(struct rdma *rd)
{
	struct dev_map *dev_map = rd->dev_map_curr;

	pr_out("%u: %s: ", dev_map->idx, dev_map->dev_name);
	pr_out("caps 0x%" PRIx64 "\n", dev_map->caps);
	return 0;
}

static int dev_one_show(struct rdma *rd)
{
	const struct rdma_cmd cmds[] = {
		{ NULL,		dev_no_args},
		{ "caps",	dev_print_caps},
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
