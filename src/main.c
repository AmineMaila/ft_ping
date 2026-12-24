#include <errno.h>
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

void sigint_handler(int signum) {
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
	t_ping_ctx ctx = {0};

	ctx.sock = -1;
	ctx.rtt_min = DBL_MAX;
	ctx.rtt_max = 0.0;
	ctx.config.interval_us = DEFAULT_INTERVAL_US;
	ctx.config.linger_us = DEFAULT_LINGER_US;
	ctx.config.destination = argv[1];
	ctx.config.count = 3;
	// ctx.config.verbose = true;
    ctx.id = (uint16_t)getpid();

	ctx.res = resolve_host(ctx.config.destination);
    if (ctx.res == NULL) {
        return (1);
    }

	// extract the ip string from FQDNs (used for logs)
	inet_ntop(AF_INET, &(((struct sockaddr_in *)ctx.res->ai_addr)->sin_addr), ctx.ip_str, INET_ADDRSTRLEN);

    uint8_t packet[ICMP_PACKET_SIZE];
    init_icmp_packet(packet, &ctx);

	ctx.sock = socket(ctx.res->ai_family, ctx.res->ai_socktype, ctx.res->ai_protocol);
	if (ctx.sock < 0) {
		perror("ft_ping: socket");
		freeaddrinfo(ctx.res);
		return (1);
	}
	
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