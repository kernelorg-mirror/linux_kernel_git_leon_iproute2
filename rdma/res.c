/*
 * res.c	RDMA tool
 *
 *              This program is free software; you can redistribute it and/or
 *              modify it under the terms of the GNU General Public License
 *              as published by the Free Software Foundation; either version
 *              2 of the License, or (at your option) any later version.
 *
 * Authors:     Leon Romanovsky <leonro@mellanox.com>
 */

#include "rdma.h"
#include <inttypes.h>

static int res_help(struct rd *rd)
{
	pr_out("Usage: %s resource\n", rd->filename);
	pr_out("          resource show [DEV]\n");
	pr_out("          resource show [qp]\n");
	pr_out("          resource show qp link [DEV/PORT]\n");
	pr_out("          resource show qp link [DEV/PORT] [FILTER-NAME FILTER-VALUE]\n");
	return 0;
}

static int res_print_summary(struct rd *rd, struct nlattr **tb)
{
	uint64_t max, curr;
	const char *name;
	int err;

	struct nlattr *nla_table = tb[RDMA_NLDEV_ATTR_RES_SUMMARY];
	struct nlattr *nla_entry;

	if (!rd->json_output)
		pr_out("curr/max: ");

	mnl_attr_for_each_nested(nla_entry, nla_table) {
		struct nlattr *nla_line[RDMA_NLDEV_ATTR_MAX] = {};
		char json_name[32];
		err = mnl_attr_parse_nested(nla_entry, rd_attr_cb, nla_line);
		if (err != MNL_CB_OK)
			return -EINVAL;

		if (!nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_NAME] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_CURR] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_MAX]) {
			return -EINVAL;
		}

		name = mnl_attr_get_str(nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_NAME]);
		curr = mnl_attr_get_u64(nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_CURR]);
		if (rd->json_output) {
			snprintf(json_name, 32, "curr_%s", name);
			jsonw_lluint_field(rd->jw, json_name, curr);
		}

		max = mnl_attr_get_u64(nla_line[RDMA_NLDEV_ATTR_RES_SUMMARY_ENTRY_MAX]);
		if (rd->json_output) {
			snprintf(json_name, 32, "max_%s", name);
			jsonw_lluint_field(rd->jw, json_name, max);
		}
		else
			pr_out("%s %"PRId64"/%"PRId64" ", name, curr, max);
	}
	return 0;
}

static int res_no_args_parse_cb(const struct nlmsghdr *nlh, void *data)
{
	struct nlattr *tb[RDMA_NLDEV_ATTR_MAX] = {};
	struct rd *rd = data;
	const char *name;
	uint32_t idx;

	mnl_attr_parse(nlh, 0, rd_attr_cb, tb);
	if (!tb[RDMA_NLDEV_ATTR_DEV_INDEX] ||
	    !tb[RDMA_NLDEV_ATTR_DEV_NAME] ||
	    !tb[RDMA_NLDEV_ATTR_RES_SUMMARY])
		return MNL_CB_ERROR;

	idx =  mnl_attr_get_u32(tb[RDMA_NLDEV_ATTR_DEV_INDEX]);
	name = mnl_attr_get_str(tb[RDMA_NLDEV_ATTR_DEV_NAME]);
	if (rd->json_output) {
		jsonw_uint_field(rd->jw, "ifindex", idx);
		jsonw_string_field(rd->jw, "ifname", name);
	} else {
		pr_out("%u: %s: ", idx, name);
	}
	/* print general statistics */
	res_print_summary(rd, tb);

	if (!rd->json_output)
		pr_out("\n");
	return MNL_CB_OK;
}

static int _res_send_msg(struct rd *rd, uint32_t command, mnl_cb_t callback)
{
	uint32_t flags = NLM_F_REQUEST | NLM_F_ACK;
	uint32_t seq;
	int ret;

	if (command != RDMA_NLDEV_CMD_RES_GET)
		flags |= NLM_F_DUMP;

	rd_prepare_msg(rd, command, &seq, flags);
	mnl_attr_put_u32(rd->nlh, RDMA_NLDEV_ATTR_DEV_INDEX, rd->dev_idx);
	if (rd->port_idx)
		mnl_attr_put_u32(rd->nlh, RDMA_NLDEV_ATTR_PORT_INDEX, rd->port_idx);

	ret = rd_send_msg(rd);
	if (ret)
		return ret;

	if (rd->json_output)
		jsonw_start_object(rd->jw);
	ret = rd_recv_msg(rd, callback, rd, seq);
	if (rd->json_output)
		jsonw_end_object(rd->jw);
	return ret;
}

#define RES_FUNC(name, command, valid_filters, strict_port) \
	static int _##name(struct rd *rd)\
	{\
		return _res_send_msg(rd, command, name##_parse_cb);\
	}\
	static int name(struct rd *rd)\
	{\
		int ret;\
		if ((ret = rd_build_filter(rd, valid_filters)))\
			return ret;\
		if ((uintptr_t)valid_filters != (uintptr_t)NULL &&\
		    (ret = rd_set_arg_to_devname(rd)))\
			return ret;\
		return rd_exec_link(rd, _##name, strict_port);\
	}

struct column {
	char filter_name[32];
	char column_name[32];
	bool in_simple_view;
};

static bool show_column(struct rd *rd, struct column *c)
{
	if (rd_check_is_key_exist(rd, "display"))
		return rd_check_is_string_filtered(rd, "display", c->filter_name);

	if (!rd->show_details)
		return c->in_simple_view;
	return true;
}

static const char *path_mig_to_str(uint8_t idx)
{
	static const char * const path_mig_str[] = { "MIGRATED",
						     "REARM", "ARMED" };

	if (idx < ARRAY_SIZE(path_mig_str))
		return path_mig_str[idx];
	return "UNKNOWN";
}

static const char *qp_states_to_str(uint8_t idx)
{
	static const char * const qp_states_str[] = { "RESET", "INIT",
						      "RTR", "RTS", "SQD",
						      "SQE", "ERR" };

	if (idx < ARRAY_SIZE(qp_states_str))
		return qp_states_str[idx];
	return "UNKNOWN";
}

static const char *qp_types_to_str(uint8_t idx)
{
	static const char * const qp_types_str[] = { "SMI", "GSI", "RC",
						     "UC", "UD", "RAW_IPV6",
						     "RAW_ETHERTYPE",
						     "UNKNOWN", "RAW_PACKET",
						     "XRC_INI", "XRC_TGT" };

	if (idx < ARRAY_SIZE(qp_types_str))
		return qp_types_str[idx];
	return "UNKNOWN";
}

static int res_qp_parse_cb(const struct nlmsghdr *nlh, void *data)
{
	static struct column c[] = { { .filter_name = "lqpn",
				       .column_name = "LQPN       ",
				       .in_simple_view = true },
				     { .filter_name = "rqpn",
				       .column_name = "RQPN       " },
				     { .filter_name = "type",
				       .column_name = "TYPE  ",
					.in_simple_view = true },
				     { .filter_name = "state",
				       .column_name = "STATE  ",
				       .in_simple_view = true },
				     { .filter_name = "pid",
				       .column_name = "PID        ",
				       .in_simple_view = true },
				     { .filter_name = "comm",
				       .column_name = "COMM            ",
				       .in_simple_view = true },
				     { .filter_name = "sq-psn",
				       .column_name = "SQ-PSN     " },
				     { .filter_name = "rq-psn",
				       .column_name = "RQ-PSN     " },
				     { .filter_name = "path-mig",
				       .column_name = "PATH-MIG        " } };

	struct nlattr *tb[RDMA_NLDEV_ATTR_MAX] = {};
	struct nlattr *nla_table, *nla_entry;
	static bool print_header = true;
	struct rd *rd = data;
	uint32_t cidx, idx;
	const char *name;

	mnl_attr_parse(nlh, 0, rd_attr_cb, tb);
	if (!tb[RDMA_NLDEV_ATTR_DEV_INDEX] ||
	    !tb[RDMA_NLDEV_ATTR_DEV_NAME] ||
	    !tb[RDMA_NLDEV_ATTR_RES_QP])
		return MNL_CB_ERROR;

	name = mnl_attr_get_str(tb[RDMA_NLDEV_ATTR_DEV_NAME]);
	idx =  mnl_attr_get_u32(tb[RDMA_NLDEV_ATTR_DEV_INDEX]);
	nla_table = tb[RDMA_NLDEV_ATTR_RES_QP];
	if (!rd->json_output && print_header) {
		pr_out("DEV/PORT  ");
		for (cidx = 0; cidx < ARRAY_SIZE(c); cidx++)
			if (show_column(rd, &c[cidx]))
				pr_out("%s", c[cidx].column_name);
		pr_out("\n");
		print_header = false;
	}

	mnl_attr_for_each_nested(nla_entry, nla_table) {
		struct nlattr *nla_line[RDMA_NLDEV_ATTR_MAX] = {};
		uint32_t lqpn, rqpn = 0, rq_psn = 0, sq_psn;
		uint8_t type, state, path_mig_state = 0;
		uint32_t port = 0, pid = 0;
		bool ignore_value = false;
		char port_name[32];
		const char *comm;
		int err;

		err = mnl_attr_parse_nested(nla_entry, rd_attr_cb, nla_line);
		if (err != MNL_CB_OK)
			return -EINVAL;

		if (!nla_line[RDMA_NLDEV_ATTR_RES_LQPN] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_SQ_PSN] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_TYPE] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_STATE] ||
		    !nla_line[RDMA_NLDEV_ATTR_RES_PID_COMM]) {
			return -EINVAL;
		}

		if (nla_line[RDMA_NLDEV_ATTR_PORT_INDEX])
			port = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_PORT_INDEX]);

		if (port != rd->port_idx)
			continue;

		if (nla_line[RDMA_NLDEV_ATTR_PORT_INDEX])
			snprintf(port_name, 32, "%s/%u", name, port);
		else
			snprintf(port_name, 32, "%s/-", name);

		lqpn = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_RES_LQPN]);
		if (rd_check_is_filtered(rd, "lqpn", lqpn, false))
			continue;

		if (nla_line[RDMA_NLDEV_ATTR_RES_RQPN])
			rqpn = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_RES_RQPN]);
		else
			ignore_value = true;

		if (rd_check_is_filtered(rd, "rqpn", rqpn, ignore_value))
			continue;

		if (nla_line[RDMA_NLDEV_ATTR_RES_RQ_PSN])
			rq_psn = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_RES_RQ_PSN]);

		sq_psn = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_RES_SQ_PSN]);
		if (nla_line[RDMA_NLDEV_ATTR_RES_PATH_MIG_STATE])
			path_mig_state = mnl_attr_get_u8(nla_line[RDMA_NLDEV_ATTR_RES_PATH_MIG_STATE]);
		type = mnl_attr_get_u8(nla_line[RDMA_NLDEV_ATTR_RES_TYPE]);
		state = mnl_attr_get_u8(nla_line[RDMA_NLDEV_ATTR_RES_STATE]);

		if (nla_line[RDMA_NLDEV_ATTR_RES_PID])
			pid = mnl_attr_get_u32(nla_line[RDMA_NLDEV_ATTR_RES_PID]);

		if (rd_check_is_filtered(rd, "pid", pid, false))
			continue;

		comm = mnl_attr_get_str(nla_line[RDMA_NLDEV_ATTR_RES_PID_COMM]);

		if (rd->json_output) {
			jsonw_start_array(rd->jw);
			jsonw_uint_field(rd->jw, "ifindex", idx);
			if (nla_line[RDMA_NLDEV_ATTR_PORT_INDEX])
				jsonw_uint_field(rd->jw, "port", port);
			jsonw_string_field(rd->jw, "ifname", port_name);
			jsonw_uint_field(rd->jw, "lqpn", lqpn);
			if (nla_line[RDMA_NLDEV_ATTR_RES_RQPN])
				jsonw_uint_field(rd->jw, "rqpn", rqpn);
			if (nla_line[RDMA_NLDEV_ATTR_RES_RQ_PSN])
				jsonw_uint_field(rd->jw, "rq-psn", rq_psn);
			if (nla_line[RDMA_NLDEV_ATTR_RES_SQ_PSN])
				jsonw_uint_field(rd->jw, "sq-psn", sq_psn);
			if (nla_line[RDMA_NLDEV_ATTR_RES_PATH_MIG_STATE])
				jsonw_string_field(rd->jw, "path-mig-state",
						   path_mig_to_str(path_mig_state));

			jsonw_string_field(rd->jw, "type", qp_types_to_str(type));
			jsonw_string_field(rd->jw, "state", qp_states_to_str(state));
			if (nla_line[RDMA_NLDEV_ATTR_RES_PID])
				jsonw_uint_field(rd->jw, "pid", pid);
			jsonw_string_field(rd->jw, "comm", comm);
			jsonw_end_array(rd->jw);
		} else {
			pr_out("%-10s", port_name);
			for (cidx = 0; cidx < ARRAY_SIZE(c); cidx++)
				if (show_column(rd, &c[cidx])) {
					if (!strcmpx(c[cidx].filter_name, "lqpn"))
						pr_out("%-11u", lqpn);
					if (!strcmpx(c[cidx].filter_name, "rqpn")) {
						if (nla_line[RDMA_NLDEV_ATTR_RES_RQPN])
							pr_out("%-11u", rqpn);
						else
							pr_out("%-11s", "---");
					}
					if (!strcmpx(c[cidx].filter_name, "type"))
						pr_out("%-6s", qp_types_to_str(type));
					if (!strcmpx(c[cidx].filter_name, "state"))
						pr_out("%-7s", qp_states_to_str(state));
					if (!strcmpx(c[cidx].filter_name, "rq-psn")) {
						if (nla_line[RDMA_NLDEV_ATTR_RES_RQ_PSN])
							pr_out("%-11d", rq_psn);
						else
							pr_out("%-11s", "---");
					}
					if (!strcmpx(c[cidx].filter_name, "sq-psn"))
						pr_out("%-11d", sq_psn);
					if (!strcmpx(c[cidx].filter_name, "path-mig")) {
						if (nla_line[RDMA_NLDEV_ATTR_RES_PATH_MIG_STATE])
							pr_out("%-16s", path_mig_to_str(path_mig_state));
						else
							pr_out("%-16s", "---");
					}
					if (!strcmpx(c[cidx].filter_name, "pid"))
						pr_out("%-11d", pid);
					if (!strcmpx(c[cidx].filter_name, "comm")) {
						if (nla_line[RDMA_NLDEV_ATTR_RES_PID]) {
							pr_out("%-16s ", comm);
						} else {
							char tmp[18];

							snprintf(tmp, sizeof(tmp), "[%s]", comm);
							pr_out("%-16s", tmp);
						}
					}
			}
			pr_out("\n");
		}
	}
	return MNL_CB_OK;
}

RES_FUNC(res_no_args,	RDMA_NLDEV_CMD_RES_GET,	NULL, true);

static const char * const qp_valid_filters[] = { "link", "lqpn", "rqpn",
						 "pid", "display", NULL };
RES_FUNC(res_qp,	RDMA_NLDEV_CMD_RES_QP_GET, qp_valid_filters, false);

static int res_show(struct rd *rd)
{
	const struct rd_cmd cmds[] = {
		{ NULL,		res_no_args	},
		{ "qp",		res_qp		},
		{ 0 }
	};

	/*
	 * Special case to support "rdma res show DEV_NAME"
	 */
	if (rd_argc(rd) == 1 && dev_map_lookup(rd, false))
		return rd_exec_dev(rd, _res_no_args);

	return rd_exec_cmd(rd, cmds, "parameter");
}

int cmd_res(struct rd *rd)
{
	const struct rd_cmd cmds[] = {
		{ NULL,		res_show },
		{ "show",	res_show },
		{ "list",	res_show },
		{ "help",	res_help },
		{ 0 }
	};

	return rd_exec_cmd(rd, cmds, "resource command");
}
