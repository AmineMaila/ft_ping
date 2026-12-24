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
		fprintf(stderr, "ft_ping: %s: %s\n", hostname, gai_strerror(status));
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
    int		packet_loss = ((ctx->sent - ctx->received) * 100) / ctx->sent;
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
        stddev = fmax(0.0, sqrt(variance));
        printf(
            "round-trip min/avg/max/stddev = %.3f/%.3f/%.3f/%.3f ms\n",
            ctx->rtt_min,
            average,
            ctx->rtt_max,
            stddev
        );
	}
}