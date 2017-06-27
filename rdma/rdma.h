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

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <getopt.h>
#include <libmnl/libmnl.h>

#include <rdma/rdma_netlink.h>
#include "list.h"

#define pr_err(args...) fprintf(stderr, ##args)
#define pr_out(args...) fprintf(stdout, ##args)

struct port_map {
	struct list_head list;
	uint32_t idx;
	uint64_t caps;
};

struct dev_map {
	struct list_head list;
	char *dev_name;
	uint32_t num_ports;
	struct list_head port_map_list;
	uint32_t idx;
	uint64_t caps;
	char *fw_version;
};

struct rdma {
	int argc;
	char **argv;
	char *filename;
	struct list_head dev_map_list;
	struct dev_map *dev_map_curr;
	struct port_map *port_map_curr;
	struct mnl_socket *nl;
	struct nlmsghdr *nlh;
	char *buff;
};

struct rdma_cmd {
	const char *cmd;
	int (*func)(struct rdma *rd);
};

/*
 * Parser interface
 */
bool rd_no_arg(struct rdma *rd);
bool rd_argv_match(struct rdma *rd, const char *pattern);
void rd_arg_inc(struct rdma *rd);
char *rd_argv(struct rdma *rd);
uint32_t get_port_from_argv(struct rdma *rd);

/*
 * Commands interface
 */
int cmd_dev(struct rdma *rd);
int cmd_link(struct rdma *rd);
int rdma_exec_cmd(struct rdma *rd, const struct rdma_cmd *c, const char *str);

/*
 * Device manipulation
 */
void rdma_free_devmap(struct rdma *rd);
struct dev_map *dev_map_lookup(struct rdma *rd, bool allow_port_index);
struct dev_map *_dev_map_lookup(struct rdma *rd, const char *dev_name);

/*
 * Netlink
 */
int rdma_send_msg(struct rdma *rd);
int rdma_recv_msg(struct rdma *rd, mnl_cb_t callback, void *data, uint32_t seq);
int rdma_prepare_msg(struct rdma *rd, uint32_t cmd, uint32_t *seq, uint16_t flags);
int rd_dev_init_cb(const struct nlmsghdr *nlh, void *data);
int rd_attr_cb(const struct nlattr *attr, void *data);
#endif /* _RDMA_TOOL_H_ */
