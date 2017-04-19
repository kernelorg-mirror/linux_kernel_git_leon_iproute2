/*
 * utils.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include <sys/types.h>
#include <dirent.h>

#include "rdma.h"

/*
 * This macro will be moved to generic layer,
 * after code will be accepted.
 * it is placed here to avoid rebases with upstream code.
 */
#define MAX(a, b)	((a) > (b) ? (a) : (b))

static int rd_argc(struct rdma *rd)
{
	return rd->argc;
}

static char *rd_argv(struct rdma *rd)
{
	if (!rd_argc(rd))
		return NULL;
	return *rd->argv;
}

static int strcmpx(const char *str1, const char *str2)
{
	if (strlen(str1) > strlen(str2))
			return -1;
	return strncmp(str1, str2, strlen(str1));
}

static bool rd_argv_match(struct rdma *rd, const char *pattern)
{
	if (!rd_argc(rd))
		return false;
	return strcmpx(rd_argv(rd), pattern) == 0;
}

static void rd_arg_inc(struct rdma *rd)
{
	if (!rd_argc(rd))
		return;
	rd->argc--;
	rd->argv++;
}

bool rd_no_arg(struct rdma *rd)
{
	return rd_argc(rd) == 0;
}

#define SYSFS_INFINIBAND "/sys/class/infiniband"
#define SYSFS_NET "/sys/class/net"
static int sysfs_read(const char *prefix, const char *name, int port, const char *field, char *res)
{
	char fpath[64];
	FILE *fentry;
	int result;

	if (port == 0)
		snprintf(fpath, 64, "%s/%s/%s", prefix, name, field);
	else
		snprintf(fpath, 64, "%s/%s/ports/%d/%s", prefix, name, port, field);

	fentry = fopen(fpath, "r");
	if (!fentry)
		return -ENOENT;

	result = fread(res, 1, 4096, fentry);
	/* Remove last "\n" */
	res[result-1] = '\0';
	fclose(fentry);
	return 0;
}

int rdma_sysfs_read_ib(const char *name, int port, const char *field, char *res)
{
	return sysfs_read(SYSFS_INFINIBAND, name, port, field, res);
}

static int sysfs_read_net(const char *name,  const char *field, char *res)
{
	return sysfs_read(SYSFS_NET, name, 0, field, res);
}

static struct dev_map *dev_map_alloc(char *dev_name)
{
	struct dev_map *dev_map;

	dev_map = calloc(1, sizeof(*dev_map));
	if (!dev_map)
		return NULL;
	dev_map->dev_name = strdup(dev_name);
	INIT_LIST_HEAD(&dev_map->port_map_list);

	return dev_map;
}

static void port_map_free(struct port_map *port_map)
{
	free(port_map->ifname);
	free(port_map);
}

static void dev_map_free(struct dev_map *dev_map)
{
	struct port_map *port_map, *tmp;

	list_for_each_entry_safe(port_map, tmp,
				 &dev_map->port_map_list, list) {
		list_del(&port_map->list);
		port_map_free(port_map);
	}

	free(dev_map->dev_name);
	free(dev_map);
}

void dev_map_cleanup(struct rdma *rd)
{
	struct dev_map *dev_map, *tmp;

	list_for_each_entry_safe(dev_map, tmp,
				 &rd->dev_map_list, list) {
		list_del(&dev_map->list);
		dev_map_free(dev_map);
	}
}

uint32_t get_port_from_argv(struct rdma *rd)
{
	char *slash;

	slash = strchr(rd_argv(rd), '/');
	/* if no port found, return 0 */
	return (slash) ? (atoi(slash + 1)):0;
}

struct dev_map *dev_map_lookup(struct rdma *rd, bool allow_port_index)
{
	struct dev_map *dev_map;
	char *dev_name;
	char *slash;

	dev_name = strdup(rd_argv(rd));
	if (allow_port_index) {
		slash = strrchr(dev_name, '/');
		if (slash)
			*slash = '\0';
	}

	list_for_each_entry(dev_map, &rd->dev_map_list, list)
		if (strcmp(dev_name, dev_map->dev_name) == 0) {
			free(dev_name);
			return dev_map;
		}

	free(dev_name);
	return NULL;
}

static bool is_dots(char *name)
{
	if (!strcmp(name, ".") || !strcmp(name, ".."))
		return true;
	return false;
}

static char *find_ifname(struct dev_map *dev_map, uint32_t port)
{
	struct dirent *dentry, *drentry;
	char data[4096];
	char drpath[64];
	uint32_t net_port;
	DIR *dir, *drdir;
	char *ifname = NULL;

	dir = opendir(SYSFS_NET);
	if (!dir)
		return NULL;

	while ((dentry = readdir(dir))) {
		if (is_dots(dentry->d_name))
			continue;

		if (sysfs_read_net(dentry->d_name, "dev_id", data))
			continue;

		/* handle up to 9 ports, due to insufficient handling of hex  */
		net_port = strtoul(data, NULL, 16);

		snprintf(drpath, 64, "%s/%s/device/infiniband/", SYSFS_NET, dentry->d_name);

		drdir = opendir(drpath);
		if (!drdir)
			continue;

		while ((drentry = readdir(drdir))) {
			if (is_dots(drentry->d_name))
				continue;
			if (!strcmp(drentry->d_name, dev_map->dev_name) &&
			    net_port == port - 1) {
				ifname = strdup(dentry->d_name);
				closedir(drdir);
				return ifname;
			}
		}

		closedir(drdir);

	}

	closedir(dir);
	return NULL;
}

static struct port_map *port_map_alloc(struct dev_map *dev_map, uint32_t port)
{
	struct port_map *port_map;

	port_map = calloc(1, sizeof(*port_map));
	if (!port_map)
		return NULL;

	port_map->idx = port;
	/*
	 * Expensive operation in sysfs world, need to rescan all net devices.
	 * Hopefuly, it is one time operation.
	 * In netlink, it will be simpler
	 */
	port_map->ifname = find_ifname(dev_map, port);
	return port_map;
}

int dev_map_init(struct rdma *rd)
{
	struct dev_map *dev_map;
	struct port_map *port_map;
	struct dirent *dentry, *pentry;
	uint32_t i = 1;
	uint32_t num_ports = 0;
	char ports_name[64];
	DIR *dir, *pdir;
	dir = opendir(SYSFS_INFINIBAND);
	if (!dir)
		return -ENOENT;

	while ((dentry = readdir(dir))) {
		num_ports = 0;
		if (is_dots(dentry->d_name))
			continue;

		dev_map = dev_map_alloc(dentry->d_name);
		if (!dev_map)
			/* The main function will cleanup the allocations */
			return -ENOMEM;
		list_add_tail(&dev_map->list, &rd->dev_map_list);
		dev_map->idx = i;
		i++;

		snprintf(ports_name, 64, "%s/%s/ports/", SYSFS_INFINIBAND, dentry->d_name);
		pdir = opendir(ports_name);
		while ((pentry = readdir(pdir))) {
			int port;
			if (is_dots(pentry->d_name))
				continue;

			port = atoi(pentry->d_name);
			port_map = port_map_alloc(dev_map, port);
			if (!port_map)
				return -ENOENT;
			list_add_tail(&port_map->list, &dev_map->port_map_list);
			num_ports = MAX(num_ports, port);
		}
		closedir(pdir);
		dev_map->num_ports = num_ports;
	}
	closedir(dir);

	/* num_ports == 0 => no devices in infiniband folder */
	return (num_ports) ? 0:(-ENOENT);
}

int rdma_exec_cmd(struct rdma *rd, const struct rdma_obj *objs, const char *str)
{
	const struct rdma_obj *o;

	/* First argument in objs table is default variant */
	if (rd_no_arg(rd))
		return objs->func(rd);

	for (o = objs + 1; o->cmd; ++o) {
		if (rd_argv_match(rd, o->cmd)) {
			/* Move to next argument */
			rd_arg_inc(rd);
			return o->func(rd);
		}
	}

	pr_err("Unknown %s '%s'.\n", str, rd_argv(rd));
	return 0;
}
