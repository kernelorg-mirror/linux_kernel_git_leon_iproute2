/*
 * providers.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"

static void providers_help(char *filename)
{
	pr_out("Usage: %s providers show [ DEV ]\n", filename);
}

int obj_providers(struct rdma *rd)
{
	if (dev_map_init(rd)) {
		pr_err("There are no RDMA devices\n");
		return -ENOENT;
	}

	providers_help(rd->filename);
	return 0;
}
