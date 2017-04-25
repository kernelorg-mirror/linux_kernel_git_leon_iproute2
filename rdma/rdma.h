/*
 * rdma.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */
#ifndef _RDMA_TOOL_H_
#define _RDMA_TOOL_H_

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <getopt.h>
#include <stdbool.h>

#include "list.h"

#define pr_err(args...) fprintf(stderr, ##args)
#define pr_out(args...) fprintf(stdout, ##args)

enum rt_protocols {
	RT_PROTOCOL_IB,
	RT_PROTOCOL_IWARP,
	RT_PROTOCOL_ROCE_V1,
	RT_PROTOCOL_ROCE_V2,
	RT_PROTOCOL_OPA,
	RT_NO_PROTOCOL
};

struct port_map {
	struct list_head list;
	char *ifname;
	uint32_t idx;
};

struct dev_map {
	struct list_head list;
	char *dev_name;
	uint32_t num_ports;
	struct list_head port_map_list;
	uint32_t idx;
};

struct rdma {
	int argc;
	char **argv;
	char *filename;
	struct list_head dev_map_list;
};

struct rdma_obj {
	const char *cmd;
	int (*func)(struct rdma *rd);
};

/*
 * Command interfaces
 */
int obj_dev(struct rdma *rd);
int obj_link(struct rdma *rd);
int obj_ipoib(struct rdma *rd);
int obj_memory(struct rdma *rd);
int obj_protocols(struct rdma *rd);
int obj_stats(struct rdma *rd);
int obj_providers(struct rdma *rd);
int obj_monitor(struct rdma *rd);

/*
 * Parser interface
 */
bool rd_no_arg(struct rdma *rd);
uint32_t get_port_from_argv(struct rdma *rd);
bool rd_no_arg(struct rdma *rd);
bool rd_argv_match(struct rdma *rd, const char *pattern);
void rd_arg_inc(struct rdma *rd);
uint32_t get_port_from_argv(struct rdma *rd);

int rdma_exec_cmd(struct rdma *rd, const struct rdma_obj *o, const char *str);
int rdma_sysfs_read_ib(const char *name, int port, const char *field, char *res);

/*
 * Device manipulation
 */
int dev_map_init(struct rdma *rd);
void dev_map_cleanup(struct rdma *rd);
struct dev_map *dev_map_lookup(struct rdma *rd, bool allow_port_index);
#endif /* _RDMA_TOOL_H_ */
