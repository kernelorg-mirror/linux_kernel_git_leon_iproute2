/*
 * link.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"

static int link_help(struct rdma *rd)
{
	pr_out("Usage: %s link show [DEV/PORT_INDEX]\n", rd->filename);
	pr_out("       %s link show DEV/PORT_INDEX caps\n", rd->filename);
	return 0;
}

static const char *link_caps[64] = {
	"UNKNOWN",
	"PORT_SM",
	"PORT_NOTICE",
	"PORT_TRAP",
	"PORT_OPT_IPD",
	"PORT_AUTO_MIGR",
	"PORT_SL_MAP",
	"PORT_MKEY_NVRAM",
	"PORT_PKEY_NVRAM",
	"PORT_LED_INFO",
	"PORT_SM_DISABLED",
	"PORT_SYS_IMAGE_GUID",
	"PORT_PKEY_SW_EXT_PORT_TRAP",
	"UNKNOWN",
	"PORT_EXTENDED_SPEEDS",
	"UNKNOWN",
	"PORT_CM",
	"PORT_SNMP_TUNNEL",
	"PORT_REINIT",
	"PORT_DEVICE_MGMT",
	"PORT_VENDOR_CLASS",
	"PORT_DR_NOTICE",
	"PORT_CAP_MASK_NOTICE",
	"PORT_BOOT_MGMT",
	"PORT_LINK_LATENCY",
	"PORT_CLIENT_REG",
	"PORT_IP_BASED_GIDS",
};

static int link_print_caps(struct rdma *rd)
{
	struct port_map *port_map = rd->port_map_curr;
	struct dev_map *dev_map = rd->dev_map_curr;
	uint64_t caps = port_map->caps;
	uint32_t idx;

	pr_out("%u/%u: %s/%u: ", dev_map->idx, port_map->idx, dev_map->dev_name, port_map->idx);
	pr_out("caps 0x%" PRIx64 "\n", port_map->caps);
	pr_out("Bit\tDescription\n");
	pr_out("------------------------------------------\n");
	for (idx = 0; idx < 64; idx++) {
		if (caps & 0x1)
			pr_out(" %02u\t%s\n", idx, link_caps[idx]?link_caps[idx]:"UNKNONW");
		caps >>= 0x1;
	}
	return 0;
}

static int link_no_args(struct rdma *rd)
{
	struct port_map *port_map = rd->port_map_curr;
	struct dev_map *dev_map = rd->dev_map_curr;

	pr_out("%u/%u: %s/%u: ", dev_map->idx, port_map->idx, dev_map->dev_name, port_map->idx);
	pr_out("caps 0x%" PRIx64 "\n", port_map->caps);
	return 0;
}

static int link_one_show(struct rdma *rd)
{
	const struct rdma_cmd cmds[] = {
		{ NULL,		link_no_args},
		{ "caps",	link_print_caps},
		{ 0 }
	};

	return rdma_exec_cmd(rd, cmds, "parameter");

}

static int port_init_cb(const struct nlmsghdr *nlh, void *data)
{
	struct nlattr *tb[RDMA_NLDEV_ATTR_MAX] = {};
	struct port_map *port_map;
	struct dev_map *dev_map;
	struct rdma *rd = data;
	uint32_t port_idx;
	uint32_t caps;

	mnl_attr_parse(nlh, 0, rd_attr_cb, tb);
	if (!tb[RDMA_NLDEV_ATTR_DEV_INDEX] || !tb[RDMA_NLDEV_ATTR_DEV_NAME])
		return MNL_CB_ERROR;
	if (!tb[RDMA_NLDEV_ATTR_PORT_INDEX]) {
		pr_err("This tool doesn't support switches yet\n");
		return MNL_CB_ERROR;
	}

	dev_map = rd->dev_map_curr;

	port_idx = mnl_attr_get_u32(tb[RDMA_NLDEV_ATTR_PORT_INDEX]);
	caps = mnl_attr_get_u64(tb[RDMA_NLDEV_ATTR_CAP_FLAGS]);

	list_for_each_entry(port_map, &dev_map->port_map_list, list) {
		if (port_map->idx != port_idx)
			continue;

		port_map->caps = caps;
	}

	return MNL_CB_OK;
}


static int fill_port_map(struct rdma *rd)
{
	uint32_t seq;
	int ret;

	rdma_prepare_msg(rd, RDMA_NLDEV_CMD_PORT_GET, &seq, (NLM_F_REQUEST | NLM_F_ACK | NLM_F_DUMP));
	mnl_attr_put_u32(rd->nlh, RDMA_NLDEV_ATTR_DEV_INDEX, rd->dev_map_curr->idx);
	if ((ret = rdma_send_msg(rd)))
		return ret;

	return rdma_recv_msg(rd, port_init_cb, rd, seq);
}

static int link_show(struct rdma *rd)
{
	struct port_map *port_map;
	struct dev_map *dev_map;
	int ret = 0;

	if (rd_no_arg(rd)) {
		list_for_each_entry(dev_map, &rd->dev_map_list, list) {
			rd->dev_map_curr = dev_map;
			ret = fill_port_map(rd);
			if (ret)
				return ret;

			list_for_each_entry(port_map, &dev_map->port_map_list, list) {
				rd->port_map_curr = port_map;
				ret = link_one_show(rd);
				if (ret)
					return ret;
			}
		}

	}
	else {
		uint32_t port;
		rd->dev_map_curr = dev_map_lookup(rd, true);
		port = get_port_from_argv(rd);
		if (!rd->dev_map_curr || port > rd->dev_map_curr->num_ports) {
			pr_err("Wrong device name\n");
			return -ENOENT;
		}
		rd_arg_inc(rd);

		ret = fill_port_map(rd);
		if (ret)
			return ret;

		list_for_each_entry(port_map, &rd->dev_map_curr->port_map_list, list) {
			rd->port_map_curr = port_map;
			if (port && port_map->idx != port)
				continue;

			if (!port || port_map->idx == port) {
				ret = link_one_show(rd);
				if (ret)
					return ret;
			}
		}

	}
	return ret;
}

int cmd_link(struct rdma *rd)
{
	const struct rdma_cmd cmds[] = {
		{ NULL,		link_show },
		{ "show",	link_show },
		{ "list",	link_show },
		{ "help",	link_help },
		{ 0 }
	};

	return rdma_exec_cmd(rd, cmds, "link command");
}
