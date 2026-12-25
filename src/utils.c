#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "../include/ping.h"

void print_help(void)
{
    printf(
        "Usage: ft_ping [OPTION...] HOST\n"
        "Send ICMP Echo Requests to a network host.\n"
        "\n"
        "  -c, --count=NUMBER       stop after sending NUMBER packets\n"
        "  -f, --flood              flood ping (root only)\n"
        "  -i, --interval=NUMBER    wait NUMBER seconds between packets\n"
        "  -l, --preload=NUMBER     send NUMBER packets immediately\n"
        "                           before resuming normal mode (root only)\n"
        "  -p, --pattern=PATTERN    fill ICMP payload with a hexadecimal pattern\n"
        "      --ttl=NUMBER         set the IP time-to-live (1-255)\n"
        "  -v, --verbose            verbose output\n"
        "  -W, --linger=NUMBER      number of seconds to wait for responses\n"
        "  -h, -?, --help           display this help and exit\n"
    );
}

uint64_t    get_time_us(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return ((uint64_t)ts.tv_sec * 1000000
            + ts.tv_nsec / 1000);
}

struct addrinfo *resolve_host(const char* hostname)
{
	struct addrinfo hints, *res;

	memset(&hints, 0, sizeof(hints));

	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_RAW;
	hints.ai_protocol = IPPROTO_ICMP;


	int status = getaddrinfo(hostname, NULL, &hints, &res);

	if (status != 0) {
		fprintf(stderr, "ft_ping: unknown host\n");
		return NULL;
	}

	return res;
}

void    print_initial_log(t_ping_ctx* ctx)
{
	printf(
		"PING %s (%s): %d data bytes",
		ctx->config.destination,
		ctx->ip_str,
		PAYLOAD_SIZE
	);
    if (ctx->config.verbose)
        printf(", id 0x%04x = %u", ctx->id, ctx->id);
    printf("\n");
}

void    mark_answered(t_ping_ctx *ctx, uint16_t sequence)
{
    if (!ctx->answered[sequence])
    {
        ctx->answered[sequence] = true;
        ctx->answers++;
    }
}

void    print_stats(t_ping_ctx *ctx) {
    int		packet_loss = ctx->sent ? ((ctx->sent - ctx->received) * 100) / ctx->sent : 0;
	size_t	n = ctx->received + ctx->duplicates;
	char	dup_buf[32] = "";
	double	average;
	double	variance;
	double	stddev;

	if (ctx->duplicates > 0)
		snprintf(dup_buf, sizeof(dup_buf), ", +%zu duplicates", ctx->duplicates);

    printf(
        "--- %s ping statistics ---\n"
        "%zu packets transmitted, %zu packets received%s, %d%% packet loss\n",
		ctx->config.destination,
        ctx->sent,
        ctx->received,
		dup_buf,
        packet_loss
    );
	if (n > 0)
	{
        average = ctx->rtt_sum / n;
        variance = (ctx->rtt_sum_sq / n) - average * average;
        stddev = sqrt(fmax(0.0, variance));
        printf(
            "round-trip min/avg/max/stddev = %.3f/%.3f/%.3f/%.3f ms\n",
            ctx->rtt_min,
            average,
            ctx->rtt_max,
            stddev
        );
	}
}

static uint16_t read_16bits(const uint8_t *p)
{
	return (uint16_t)(p[0] << 8) | p[1];
}

void	dump_icmp_error(t_icmp_view *view)
{
	const uint8_t	*ip = view->icmp + ICMP_HEADER_SIZE;
	char			src[INET_ADDRSTRLEN];
	char			dst[INET_ADDRSTRLEN];
	size_t			hlen = (ip[0] & 0x0F) * 4;
	uint16_t		total = read_16bits(ip + 2);
	const uint8_t	*icmp = ip + hlen;

	printf("IP Hdr Dump:\n ");
	for (size_t i = 0; i < IPV4_HEADER_SIZE; i++)
		printf("%02x%s", ip[i], i % 2 ? " " : "");
	printf("\n");

	printf("Vr HL TOS  Len   ID Flg  off TTL Pro  cks      Src\tDst\tData\n");
	// version, Header_len, TOS, Total Len.
	printf(" %x  %x  %02x %04x", ip[0] >> 4, ip[0] & 0x0F, ip[1], total);
	// ID, Flag, fragment offset.
	printf(" %04x   %x %04x", read_16bits(ip + 4), ip[6] >> 5, (ip[6] & 0x1F) << 8 | ip[7]);
	// TTL, Protocol, fragment offset.
	printf("  %02x  %02x %04x", ip[8], ip[9], read_16bits(ip + 10));

	inet_ntop(AF_INET, ip + 12, src, sizeof(src));
	inet_ntop(AF_INET, ip + 16, dst, sizeof(dst));

	printf(" %s %s ", src, dst);
	// extra ip options
	for (size_t i = IPV4_HEADER_SIZE; i < hlen; i++)
		printf ("%02x", ip[i]);
	printf("\n");

	// ICMP dump
	printf(
		"ICMP: type %u, code %u, size %zu, id 0x%04x, seq 0x%04x\n",
		icmp[0], icmp[1],
		total > hlen ? total - hlen : 0,
		read_16bits(icmp + 4),
		read_16bits(icmp + 6)
	);

}