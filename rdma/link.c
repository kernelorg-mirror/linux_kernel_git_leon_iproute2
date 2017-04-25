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
	pr_out("Usage: %s link show [ DEV | DEV/PORT ]\n", rd->filename);
	pr_out("       %s link show [ DEV | DEV/PORT ] cap_mask\n", rd->filename);
	pr_out("       %s link set DEV/PORT { type { eth | ib | auto } |\n", rd->filename);
	pr_out("                                lb_unicast { on | off } |\n");
	pr_out("                                lb_multicast { on | off } }\n");
	return 0;
}

static void print_cap_mask(uint32_t cap_mask)
{
#define PRINT_PORT_CAP(name, val, offset)		(printf(" %s %s", name, (((val) >> (offset))&0x1)?"on":"off"))

	/* Naive copy/paste from include/rdma/ib_verbs.h */
 	PRINT_PORT_CAP("sm", cap_mask, 1);
 	PRINT_PORT_CAP("notice", cap_mask, 2);
 	PRINT_PORT_CAP("trap", cap_mask, 3);
 	PRINT_PORT_CAP("opt_ipd", cap_mask, 4);
 	PRINT_PORT_CAP("auto_migr", cap_mask, 5);
	PRINT_PORT_CAP("sl_map", cap_mask, 6);
 	PRINT_PORT_CAP("mkey_nvram", cap_mask, 7);
	printf("\n\t");
 	PRINT_PORT_CAP("pkey_nvram", cap_mask, 8);
 	PRINT_PORT_CAP("led_info", cap_mask, 9);
 	PRINT_PORT_CAP("sm_disabled", cap_mask, 10);
 	PRINT_PORT_CAP("sys_image_guid", cap_mask, 11);
	PRINT_PORT_CAP("pkey_sw_ext_port_trap", cap_mask, 12);
	printf("\n\t");
	PRINT_PORT_CAP("extended_speeds", cap_mask, 14);
 	PRINT_PORT_CAP("cm", cap_mask, 16);
 	PRINT_PORT_CAP("snmp_tunnel", cap_mask, 17);
 	PRINT_PORT_CAP("reinit", cap_mask, 18);
 	PRINT_PORT_CAP("device_mgmt", cap_mask, 19);
 	PRINT_PORT_CAP("vendor_class", cap_mask, 20);
 	PRINT_PORT_CAP("dr_notice", cap_mask, 21);
	printf("\n\t");
	PRINT_PORT_CAP("cap_mask_notice", cap_mask, 22);
 	PRINT_PORT_CAP("boot_mgmt", cap_mask, 23);
 	PRINT_PORT_CAP("link_latency", cap_mask, 24);
 	PRINT_PORT_CAP("client_reg", cap_mask, 25);
 	PRINT_PORT_CAP("ip_based_gids", cap_mask, 26);
}
static void dev_one_show(struct rdma *rd, const struct dev_map *dev_map,
			 uint32_t port_idx_first, uint32_t port_idx_last)
{
	char *nodes[] = { "cap_mask",
			  "lid",
			  "lid_mask_count",
			  "link_layer",
			  "phys_state",
			  "rate",
			  "sm_lid",
			  "sm_sl",
			  "state",
       			  NULL };

	struct port_map *port_map;
	char data[4096];
	uint32_t cap_mask;
	bool cap_mask_r = false;
	int i, j;

	rd_arg_inc(rd);
	if (rd_argv_match(rd, "cap_mask"))
		cap_mask_r = true;

	for(j = port_idx_first ; j <= port_idx_last; j++) {
		pr_out("%u/%u: %s/%u:", dev_map->idx, j, dev_map->dev_name, j);
		if (cap_mask_r) {
			rdma_sysfs_read_ib(dev_map->dev_name, 1, nodes[0], data);
			cap_mask = strtoul(data, NULL, 16);
			print_cap_mask(cap_mask);
		}
		else {
			list_for_each_entry(port_map, &dev_map->port_map_list, list)
				if (j == port_map->idx)
				       printf(" ifname %s", (port_map->ifname)?:"NONE");

			for (i = 0 ; nodes[i] ; i++) {
				if (rdma_sysfs_read_ib(dev_map->dev_name, j, nodes[i], data))
					continue;

				/* Split line before "phys_state" */
				if (!strcmp(nodes[i], "phys_state"))
					printf("\n\t");

				pr_out(" %s %s", nodes[i], data);
			}
		}
		pr_out("\n");
	}
}

static int link_show(struct rdma *rd)
{
	struct dev_map *dev_map;

	if (rd_no_arg(rd)) {
		list_for_each_entry(dev_map, &rd->dev_map_list, list)
			dev_one_show(rd, dev_map, 1, dev_map->num_ports);
	}
	else {
		uint32_t port_idx;
		uint32_t num_ports;
		dev_map = dev_map_lookup(rd, true);
		port_idx = get_port_from_argv(rd);
		if (!dev_map || port_idx > dev_map->num_ports) {
			pr_err("Wrong device name\n");
			return -EINVAL;
		}
		if (port_idx)
			num_ports = port_idx;
		else {
			port_idx = 1;
			num_ports = dev_map->num_ports;
		}

		dev_one_show(rd, dev_map, port_idx, num_ports);
	}
	return 0;
}

static int link_set(struct rdma *rd)
{
	/* Not supported yet */
	return 0;
}

int obj_link(struct rdma *rd)
{
	const struct rdma_obj objs[] = {
		{ NULL, 	link_show },
		{ "show",	link_show },
		{ "list",	link_show },
		{ "set",	link_set },
		{ "help",	link_help },
		{ 0 }
	};

	if (dev_map_init(rd)) {
		pr_err("There are no RDMA devices\n");
		return -ENOENT;
	}

	return rdma_exec_cmd(rd, objs, "link command");
}
