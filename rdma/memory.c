/*
 * memory.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"

static void memory_help(char *filename)
{
	pr_out("Usage: %s memory show [ DEV ]\n", filename);
	pr_out("       %s memory set DEV { odp { off | on } |\n", filename);
	pr_out("       %s                  memic SIZE }\n", filename);
}

int obj_memory(struct rdma *rd)
{
	if (dev_map_init(rd)) {
		pr_err("There are no RDMA devices\n");
		return -ENOENT;
	}

	memory_help(rd->filename);
	return 0;
}
