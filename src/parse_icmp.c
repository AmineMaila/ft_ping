#include "../include/ping.h"
#include <netinet/in.h>
#include <unistd.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

static const char *get_icmp_error_message(uint8_t type, uint8_t code)
{
    switch (type)
    {
        case ICMP_DEST_UNREACH:
            switch (code)
            {
                case ICMP_NET_UNREACH:
                    return "Destination Network Unreachable";
                case ICMP_HOST_UNREACH:
                    return "Destination Host Unreachable";
                case ICMP_PROT_UNREACH:
                    return "Destination Protocol Unreachable";
                case ICMP_PORT_UNREACH:
                    return "Destination Port Unreachable";
                case ICMP_FRAG_NEEDED:
                    return "Fragmentation Needed";
                default:
                    return "Destination Unreachable";
            }

        case ICMP_TIME_EXCEEDED:
            switch (code)
            {
                case ICMP_EXC_TTL:
                    return "Time to live exceeded";
                case ICMP_EXC_FRAGTIME:
                    return "Fragment reassembly time exceeded";
                default:
                    return "Time Exceeded";
            }

        case ICMP_PARAMETERPROB:
            return "Parameter Problem";

        default:
            return "Unknown ICMP error";
    }
}

static bool is_icmp_error(uint8_t type)
{
    return (type == ICMP_DEST_UNREACH
         || type == ICMP_TIME_EXCEEDED
         || type == ICMP_PARAMETERPROB);
}

static bool parse_icmp_error(
	t_ping_ctx *ctx,
	t_icmp_view *view,
	t_ping_error *error
)
{
	uint16_t id;
	uint16_t sequence;

	if (view->icmp_len < ICMP_HEADER_SIZE
    	+ IPV4_HEADER_SIZE + ICMP_HEADER_SIZE)
    	return false;
	
	const uint8_t	*og_ip_packet = view->icmp + ICMP_HEADER_SIZE;
	size_t	ip_hlen = (og_ip_packet[0] & 0x0F) * 4;
	const uint8_t *og_icmp = og_ip_packet + ip_hlen;

	if (ip_hlen < IPV4_HEADER_SIZE)
		return false;

	if (view->icmp_len < ICMP_HEADER_SIZE
		+ ip_hlen + ICMP_HEADER_SIZE)
		return false;

	if ((og_ip_packet[0] >> 4) != 4)
		return false;
	
	if (og_ip_packet[IPV4_PROTOCOL_OFFSET] != IPPROTO_ICMP)
    	return false;

	struct in_addr	dest_ip = ((struct sockaddr_in *)ctx->res->ai_addr)->sin_addr;

	if (memcmp(og_ip_packet + IPV4_DST_OFFSET, &dest_ip, sizeof(struct in_addr)) != 0)
		return false;

	memcpy(&id, og_icmp + ICMP_ID_OFFSET, sizeof(id));
	if (ctx->id != ntohs(id))
		return false;

	if (og_icmp[ICMP_TYPE_OFFSET] != ICMP_ECHO
		|| og_icmp[ICMP_CODE_OFFSET] != 0)
		return false;
	
    error->type = view->icmp[ICMP_TYPE_OFFSET];
    error->code = view->icmp[ICMP_CODE_OFFSET];
    memcpy(&sequence, og_icmp + ICMP_SEQ_OFFSET, sizeof(error->sequence));
	error->sequence = ntohs(sequence);
	return true;
}

static bool	parse_echo_reply(
	t_ping_ctx *ctx,
	t_icmp_view *view,
	t_ping_reply *reply
)
{
	// minimum acceptable size we want is 16, 8 bytes of header and 8 of timestamp
	if (view->icmp_len < ICMP_HEADER_SIZE + sizeof(uint64_t))
		return false;

	if (view->icmp[ICMP_TYPE_OFFSET] != ICMP_ECHOREPLY
        || view->icmp[ICMP_CODE_OFFSET] != 0)
        return false;

	uint16_t id;
	uint64_t timestamp = 0;

    memcpy(&id, view->icmp + ICMP_ID_OFFSET, sizeof(id));
	id = ntohs(id);
	
	if (id != ctx->id)
		return false;

	memcpy(&reply->sequence, view->icmp + ICMP_SEQ_OFFSET, sizeof(reply->sequence));

	memcpy(&timestamp, view->icmp + ICMP_PAYLOAD_OFFSET, sizeof(timestamp));
	if (timestamp > get_time_us())
		return false;

	reply->sequence = ntohs(reply->sequence);
	reply->id = id;
	reply->ttl = view->ttl;
	reply->icmp_len = view->icmp_len;
	reply->timestamp = timestamp;
	return true;
}

static bool	parse_ipv4_header(
	t_icmp_view *view,
	uint8_t *buffer,
	size_t len
)
{
	if (len < IPV4_HEADER_SIZE || (buffer[0] >> 4) != 4)
		return false;

	// the stored hl is the amount of 4 byte words in the ip header
	size_t	ip_header_len = (buffer[0] & 0x0F) * 4;
	if (ip_header_len < IPV4_HEADER_SIZE
		|| ip_header_len > len)
		return false;

	uint8_t	*icmp = buffer + ip_header_len;
	size_t	icmp_len = len - ip_header_len;

	if (icmp_len < ICMP_HEADER_SIZE)
    	return false;

	if (ip_header_len < IPV4_HEADER_SIZE 
		|| ip_header_len > len)
		return false;

	if (buffer[9] != IPPROTO_ICMP)
		return false;

	if (icmp_checksum(icmp, icmp_len) != 0)
		return false;

	view->icmp = buffer + ip_header_len;
	
	view->icmp_len = icmp_len;
	view->ttl = buffer[8];
	memcpy(&view->source, buffer + 12, sizeof(view->source));
	return true;
}

void	process_icmp_packet(
	t_ping_ctx *ctx,
	uint8_t *buffer,
	size_t buflen
)
{
	t_icmp_view	view = {0};

	if (!parse_ipv4_header(&view, buffer, buflen))
		return;

	uint8_t		type = view.icmp[ICMP_TYPE_OFFSET];

	if (type == ICMP_ECHOREPLY)
	{
		t_ping_reply reply = {0};

		if (parse_echo_reply(ctx, &view, &reply)) {
			char	ip_str[INET_ADDRSTRLEN];
			double	round_trip = (double)(get_time_us() - reply.timestamp) / 1000;

            mark_answered(ctx, reply.sequence);
            if (ctx->rtt_min > round_trip) ctx->rtt_min = round_trip;
            if (ctx->rtt_max < round_trip) ctx->rtt_max = round_trip;
            ctx->rtt_sum+=round_trip;
			ctx->rtt_sum_sq+=round_trip * round_trip;

			if (inet_ntop(AF_INET, &view.source, ip_str, INET_ADDRSTRLEN) == NULL)
				strcpy(ip_str, "unknown");

			bool	duplicate = ctx->seen[reply.sequence];
			if (duplicate == true)
				ctx->duplicates++;
			else
			{
				ctx->seen[reply.sequence] = true;
				ctx->received++;
			}

			if (ctx->config.flood)
				write(1, "\b \b", 3);
			else
			{
				printf(
					"%zu bytes from %s: icmp_seq=%d ttl=%d time=%.3f ms%s\n",
					reply.icmp_len,
					ip_str,
					reply.sequence,
					reply.ttl,
					round_trip,
					duplicate ? " (DUP!)" : ""
				);
			}
			
		}
	}
	else if (is_icmp_error(type))
	{
		t_ping_error error = {0};
		if (parse_icmp_error(ctx, &view, &error))
		{
            mark_answered(ctx, error.sequence);
            if (ctx->config.verbose)
            {
                char		ip_str[INET_ADDRSTRLEN];
                const char	*err_msg = get_icmp_error_message(error.type, error.code);

                if (inet_ntop(AF_INET, &view.source, ip_str, INET_ADDRSTRLEN) == NULL)
                    return;
                printf(
                    "%ld bytes from %s: %s\n",
                    view.icmp_len,
                    ip_str,
                    err_msg
                );
            }
		}
	}

}