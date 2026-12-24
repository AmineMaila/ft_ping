#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <stdint.h>
#include "../include/ping.h"
#include <signal.h>
#include <float.h>

void    sigint_handler(int signum) {
    (void)signum;
    g_running = 0;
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