#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <stdlib.h>

# define IPV4_HEADER_SIZE 20
# define ICMP_HEADER_SIZE 8
# define PAYLOAD_SIZE 56

typedef struct ping_ctx {
    int                 sock;
    struct addrinfo     *res;
	char				*hostname;
    char                ip_str[INET_ADDRSTRLEN];
    uint16_t            id;
    int                 sent, received;
    double              rtt_min, rtt_max, rtt_sum, rtt_sum_sq;
}	ping_ctx;

typedef struct icmp_header
{
    uint8_t     type;
    uint8_t     code;
    uint16_t    checksum;
    uint16_t    identifier;
    uint16_t    sequence;
}	icmp_header;

typedef struct icmp_packet
{
	icmp_header header;
	uint8_t payload[PAYLOAD_SIZE];
}	icmp_packet;


struct addrinfo *resolve_host(char* hostname)
{
    struct addrinfo hints, *res;

	memset(&hints, 0, sizeof(hints));

	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_RAW;
	hints.ai_protocol = IPPROTO_ICMP;


	int status = getaddrinfo(hostname, NULL, &hints, &res);

	if (status != 0) {
		fprintf(stderr, "ft_ping: %s: %s\n", hostname, gai_strerror(status));
        exit(1);
	}

    return res;
}


void print_initial_log(ping_ctx* ctx)
{
	printf(
		"PING %s (%s) %d(%d) bytes of data.\n",
		ctx->hostname,
		ctx->ip_str,
		PAYLOAD_SIZE,
		PAYLOAD_SIZE + IPV4_HEADER_SIZE + ICMP_HEADER_SIZE
	);
}

icmp_packet build_icmp_packet(ping_ctx	*ctx)
{
	
}

int main(int argc, char **argv)
{
	if (argc == 1) {
		printf("ft_ping: missing host operand\n"
			"Try 'ft_ping -?' for more information.\n");
		return 1;
	}
    struct ping_ctx ctx;

	ctx.hostname = argv[1];
    ctx.res = resolve_host(ctx.hostname);

    // extract the ip string from FQDNs (used for logs)
	inet_ntop(AF_INET, &(((struct sockaddr_in *)ctx.res->ai_addr)->sin_addr), ctx.ip_str, INET_ADDRSTRLEN);

	print_initial_log(&ctx);

	icmp_packet packet = build_icmp_packet(&ctx);

    ctx.sock = socket(ctx.res->ai_family, ctx.res->ai_socktype, ctx.res->ai_protocol);
    if (ctx.sock == -1) {
        fprintf(stderr , "ft_ping: ");
        perror("socket");
        freeaddrinfo(ctx.res);
        return (1);
    }

}