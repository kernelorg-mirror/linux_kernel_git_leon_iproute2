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
	pr_out("       %s dev set DEV [ node_desc { DESCRIPTION } ]\n", rd->filename);
	/* Add masking of device capabilities */
	return 0;
}

static void dev_one_show(const struct dev_map *dev_map)
{
	char *nodes[] = { "board_id",
			  "fw_pages",
			  "fw_ver",
			  "hca_type",
			  "hw_rev",
			  "node_desc",
			  "node_guid",
			  "node_type",
			  "reg_pages",
			  "sys_image_guid",
			  /* hfi1 specific */
			  "nctxts",
			  "nfreectxts",
			  "serial",
			  "boardversion",
			  "tempsense",
			  NULL };

	char data[4096];
	int i;
	pr_out("%u: %s:", dev_map->idx, dev_map->dev_name);
	for (i = 0 ; nodes[i] ; i++) {
		if (rdma_sysfs_read_ib(dev_map->dev_name, 0, nodes[i], data))
			continue;

		/* Split line before "node_desc" */
		if (!strcmp(nodes[i], "node_desc") ||
		    !strcmp(nodes[i], "sys_image_guid"))
			printf("\n\t");

		pr_out(" %s %s", nodes[i], data);
	}
	pr_out("\n");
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

static int dev_set(struct rdma *rd)
{
	/* Not implemented yet */
	return 0;
}

int obj_dev(struct rdma *rd)
{
	const struct rdma_obj objs[] = {
		{ NULL,		dev_show },
		{ "show",	dev_show },
		{ "list",	dev_show },
		{ "set",	dev_set },
		{ "help",	dev_help },
		{ 0 }
	};

	if (dev_map_init(rd)) {
		pr_err("There are no RDMA devices\n");
		return -ENOENT;
	}

	return rdma_exec_cmd(rd, objs, "dev command");
}
