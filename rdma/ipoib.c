/*
 * ipoib.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"

static int ipoib_help(struct rdma *rd)
{
	pr_out("Usage: %s ipoib show NAME | DEV | DEV/PORT\n", rd->filename);
	pr_out("       %s ipoib set NAME [ accel { off | on } ]\n", rd->filename);
	pr_out("       %s ipoib start NAME dev DEV\n", rd->filename);
	pr_out("       %s ipoib stop NAME\n", rd->filename);
	return 0;
}

static int ipoib_show(struct rdma *rd)
{
	if (rd_no_arg(rd))
		ipoib_help(rd);

	return 0;
}

static int ipoib_set(struct rdma *rd)
{
	/* Not supported yet */
	return 0;
}

int obj_ipoib(struct rdma *rd)
{
	const struct rdma_obj objs[] = {
		{ NULL,		ipoib_show },
		{ "show",	ipoib_show },
		{ "list",	ipoib_show },
		{ "set",	ipoib_set },
		{ "help",	ipoib_help },
		{ 0 }
	};

	if (dev_map_init(rd)) {
		pr_err("There are no RDMA devices\n");
		return -ENOENT;
	}

	return rdma_exec_cmd(rd, objs, "Uknown ipoib command");
}
