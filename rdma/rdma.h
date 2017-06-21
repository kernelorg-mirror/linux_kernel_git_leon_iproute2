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
#include <inttypes.h>
#include <libmnl/libmnl.h>
#include <rdma/rdma_netlink.h>
#include "list.h"

/* THIS IS TEMP defines, need to remove once kernel is accepted */
enum {
	RDMA_NLDEV_ATTR_DEV_INDEX = 1,
	RDMA_NLDEV_ATTR_DEV_NAME,
	RDMA_NLDEV_ATTR_PORT_INDEX,
	RDMA_NLDEV_ATTR_CAP_FLAGS,
	RDMA_NLDEV_ATTR_FW_VERSION,

	RDMA_NLDEV_ATTR_NODE_GUID,
	RDMA_NLDEV_ATTR_SYS_IMAGE_GUID,
	RDMA_NLDEV_ATTR_SUBNET_PREFIX,
	RDMA_NLDEV_ATTR_LID,
	RDMA_NLDEV_ATTR_SM_LID,
	RDMA_NLDEV_ATTR_LMC,
	RDMA_NLDEV_ATTR_PORT_STATE,
	RDMA_NLDEV_ATTR_PORT_PHYS_STATE,
	RDMA_NLDEV_ATTR_DEV_NODE_TYPE,
	RDMA_NLDEV_ATTR_MAX
};
#define RDMA_NL_NLDEV RDMA_NL_I40IW
enum {
         RDMA_NLDEV_CMD_UNSPEC,

         RDMA_NLDEV_CMD_GET, /* can dump */
         RDMA_NLDEV_CMD_SET,
         RDMA_NLDEV_CMD_NEW,
         RDMA_NLDEV_CMD_DEL,

         RDMA_NLDEV_CMD_PORT_GET, /* can dump */
         RDMA_NLDEV_CMD_PORT_SET,
         RDMA_NLDEV_CMD_PORT_NEW,
         RDMA_NLDEV_CMD_PORT_DEL,

         RDMA_NLDEV_NUM_OPS
};

#define pr_err(args...) fprintf(stderr, ##args)
#define pr_out(args...) fprintf(stdout, ##args)

struct dev_map {
	struct list_head list;
	char *dev_name;
	uint32_t num_ports;
	uint32_t idx;
};

struct rdma {
	int argc;
	char **argv;
	char *filename;
	bool show_details;
	struct list_head dev_map_list;
	uint32_t dev_idx;
	uint32_t port_idx;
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
