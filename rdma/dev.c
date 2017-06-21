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

static void dev_print_caps(struct nlattr **tb)
{
	uint64_t caps;
	uint32_t idx;

	/*
	 * FIXME: move to indexes when kernel will start exporting them.
	 */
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

	if (!tb[RDMA_NLDEV_ATTR_CAP_FLAGS])
	       return;

	caps = mnl_attr_get_u64(tb[RDMA_NLDEV_ATTR_CAP_FLAGS]);

	pr_out("\n    caps: <");
	for (idx = 0; idx < 64; idx++) {
		if (caps & 0x1) {
			pr_out("%s", dev_caps[idx]?dev_caps[idx]:"UNKNONW");
			if (caps >> 0x1)
				pr_out(", ");
		}
		caps >>= 0x1;
	}

	pr_out(">");
}

static void dev_print_fw(struct nlattr **tb)
{
	if (!tb[RDMA_NLDEV_ATTR_FW_VERSION])
		return;

	pr_out("fw %s ",
	       mnl_attr_get_str(tb[RDMA_NLDEV_ATTR_FW_VERSION]));
}

static void _dev_print_be64(char *name, uint64_t val)
{
	uint16_t vp[4];

	memcpy(vp, &val, sizeof(uint64_t));
	pr_out("%s %04x:%04x:%04x:%04x ", name, vp[3], vp[2], vp[1], vp[0]);
}

static void dev_print_node_guid(struct nlattr **tb)
{
	uint64_t node_guid;

	if (!tb[RDMA_NLDEV_ATTR_NODE_GUID])
		return;

	node_guid = mnl_attr_get_u64(tb[RDMA_NLDEV_ATTR_NODE_GUID]);
	_dev_print_be64("node_guid", node_guid);
}

static void dev_print_sys_image_guid(struct nlattr **tb)
{
       uint64_t	sys_image_guid;

	if (!tb[RDMA_NLDEV_ATTR_SYS_IMAGE_GUID])
		return;

	sys_image_guid = mnl_attr_get_u64(tb[RDMA_NLDEV_ATTR_SYS_IMAGE_GUID]);
	_dev_print_be64("sys_image_guid", sys_image_guid);
}

static void dev_print_node_type(struct nlattr **tb)
{
	uint8_t node_type;
	/*
	 * FIXME: move to index exported by the kernel
	 */
	static const char *str[] = {
		"UNKNOWN",
		"SWITCH",
		"ROUTER",
		"RNIC",
		"USNIC",
		"USNIC_UDP",
	};

	if (!tb[RDMA_NLDEV_ATTR_DEV_NODE_TYPE])
		return;

	node_type = mnl_attr_get_u8(tb[RDMA_NLDEV_ATTR_DEV_NODE_TYPE]);

	if (node_type < 7 )
		pr_out("node_type %s ", str[node_type]);
	else
		pr_out("node_type UNKNOWN ");
}

static int dev_parse_cb(const struct nlmsghdr *nlh, void *data)
{
	struct nlattr *tb[RDMA_NLDEV_ATTR_MAX] = {};
	struct rdma *rd = data;

	mnl_attr_parse(nlh, 0, rd_attr_cb, tb);
	if (!tb[RDMA_NLDEV_ATTR_DEV_INDEX] || !tb[RDMA_NLDEV_ATTR_DEV_NAME])
		return MNL_CB_ERROR;

	pr_out("%u: %s: ",
	       mnl_attr_get_u32(tb[RDMA_NLDEV_ATTR_DEV_INDEX]),
	       mnl_attr_get_str(tb[RDMA_NLDEV_ATTR_DEV_NAME]));
	dev_print_node_type(tb);
	dev_print_fw(tb);
	dev_print_node_guid(tb);
	dev_print_sys_image_guid(tb);
	if (rd->show_details)
		dev_print_caps(tb);

	pr_out("\n");
	return MNL_CB_OK;
}


static int dev_no_args(struct rdma *rd)
{
	uint32_t seq;
	int ret;

	rdma_prepare_msg(rd, RDMA_NLDEV_CMD_GET, &seq, (NLM_F_REQUEST | NLM_F_ACK));
	mnl_attr_put_u32(rd->nlh, RDMA_NLDEV_ATTR_DEV_INDEX, rd->dev_idx);
	if ((ret = rdma_send_msg(rd)))
		return ret;

	return rdma_recv_msg(rd, dev_parse_cb, rd, seq);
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
			rd->dev_idx = dev_map->idx;
			ret = dev_one_show(rd);
			if (ret)
				return ret;
		}

	}
	else {
		dev_map = dev_map_lookup(rd, false);
		if (!dev_map) {
			pr_err("Wrong device name\n");
			return -ENOENT;
		}
		rd_arg_inc(rd);
		rd->dev_idx = dev_map->idx;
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
