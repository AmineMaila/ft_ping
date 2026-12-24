#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <stdlib.h>
#include "../include/ping.h"
#include <signal.h>
#include <float.h>

void    sigint_handler(int signum) {
    (void)signum;
    g_running = 0;
}

#include <inttypes.h>
#include <stdio.h>

static const char	*bool_str(bool value)
{
	if (value)
		return ("true");
	return ("false");
}

static void	print_pattern(const t_ping_config *config)
{
	size_t	i;

	printf("  pattern_len  : %zu\n", config->pattern_len);
	printf("  pattern      : ");
	if (config->pattern_len == 0)
		printf("(none)");
	i = 0;
	while (i < config->pattern_len && i < MAX_PATTERN_SIZE)
	{
		printf("%02x ", config->pattern[i]);
		i++;
	}
	printf("\n");
}

void	print_config(const t_ping_config *config)
{
	if (!config)
	{
		printf("t_ping_config: (null)\n");
		return ;
	}
	printf("t_ping_config {\n");
	printf("  verbose      : %s\n", bool_str(config->verbose));
	printf("  flood        : %s\n", bool_str(config->flood));
	printf("  interval_set : %s\n", bool_str(config->interval_set));
	printf("  count        : %zu\n", config->count);
	printf("  preload      : %zu\n", config->preload);
	printf("  interval_us  : %" PRIu64 "\n", config->interval_us);
	printf("  linger_us    : %" PRIu64 "\n", config->linger_us);
	printf("  ttl          : %" PRIu8 "\n", config->ttl);
	print_pattern(config);
	if (config->destination)
		printf("  destination  : %s\n", config->destination);
	else
		printf("  destination  : (null)\n");
	printf("}\n");
}

int main(int argc, char **argv)
{
	if (argc == 1) {
		printf("ft_ping: missing host operand\n"
			"Try 'ft_ping -?' for more information.\n");
		return 1;
	}
    uint8_t     packet[ICMP_PACKET_SIZE];
	t_ping_ctx ctx = {
        .sock = -1,
        .rtt_min = DBL_MAX,
        .rtt_max = 0.0,
        .config = {
            .interval_us = DEFAULT_INTERVAL_US,
            .linger_us = DEFAULT_LINGER_US
        },
        .id = getpid()
    };

    if (parse_args(argc, argv, &ctx.config) == -1 || validate_config(&ctx.config) == -1)
        return 1;

    print_config(&ctx.config);
    ctx.res = resolve_host(ctx.config.destination);
    if (ctx.res == NULL) {
        return (1);
    }

	// extract the ip string from FQDNs (used for logs)
	inet_ntop(AF_INET, &(((struct sockaddr_in *)ctx.res->ai_addr)->sin_addr), ctx.ip_str, INET_ADDRSTRLEN);

	ctx.sock = socket(ctx.res->ai_family, ctx.res->ai_socktype, ctx.res->ai_protocol);
	if (ctx.sock < 0) {
		perror("ft_ping: socket");
		freeaddrinfo(ctx.res);
		return (1);
	}
    if (ctx.config.ttl > 0) {
        if (setsockopt(ctx.sock, IPPROTO_IP, IP_TTL, &ctx.config.ttl, sizeof(ctx.config.ttl)) < 0)
        {
            perror("ft_ping: --ttl");
            close(ctx.sock);
            freeaddrinfo(ctx.res);
            return 1;
        }
    }

    init_icmp_packet(packet, &ctx);
    signal(SIGINT, sigint_handler);
	print_initial_log(&ctx);

    if (run(&ctx, packet) == -1)
	{
		close(ctx.sock);
		freeaddrinfo(ctx.res);
		return (1);
	}
    print_stats(&ctx);

	freeaddrinfo(ctx.res);
	close(ctx.sock);
    return (0);
}