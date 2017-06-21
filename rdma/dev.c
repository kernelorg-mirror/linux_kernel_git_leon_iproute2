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

	/*
	 * Example of set command:
	 * pr_out("       %s dev set DEV [ node_desc { DESCRIPTION } ]\n", rd->filename);
	 */
	return 0;
}

static void dev_one_show(const struct dev_map *dev_map)
{
	pr_out("%u: %s:\n", dev_map->idx, dev_map->dev_name);
}

static int dev_show(struct rdma *rd)
{
	struct dev_map *dev_map;

	if (rd_no_arg(rd)) {
		list_for_each_entry(dev_map, &rd->dev_map_list, list)
			dev_one_show(dev_map);
	}
	else {
		dev_map = dev_map_lookup(rd, false);
		if (!dev_map) {
			pr_err("Wrong device name\n");
			return -ENOENT;
		}
		dev_one_show(dev_map);
	}
	return 0;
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
