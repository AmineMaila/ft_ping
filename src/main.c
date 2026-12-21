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
#include <stdbool.h>

# define DEFAULT_PAYLOAD_SIZE 56
# define DEFAULT_INTERVAL_US 1000000
# define FLOOD_INTERVAL_US   10000
# define DEFAULT_LINGER_US   10000000
# define MAX_PATTERN_SIZE    16

# define ICMP_TYPE_OFFSET      0
# define ICMP_CODE_OFFSET      1
# define ICMP_CHECKSUM_OFFSET  2
# define ICMP_ID_OFFSET        4
# define ICMP_SEQ_OFFSET       6
# define ICMP_PAYLOAD_OFFSET   8

# define IPV4_HEADER_SIZE 20
# define ICMP_HEADER_SIZE 8
# define ICMP_PACKET_SIZE (ICMP_HEADER_SIZE + DEFAULT_PAYLOAD_SIZE)

typedef struct s_ping_config
{
	bool        verbose;
	bool        flood;
	bool		interval_set;

	size_t      count;
	size_t      preload;
	uint64_t    interval_us;

	uint8_t     pattern[MAX_PATTERN_SIZE];
	size_t      pattern_len;
	const char  *destination;
}   t_ping_config;

typedef struct s_ping_ctx {

	t_ping_config       config;

	int                 sock;
	struct addrinfo     *res;
	char                ip_str[INET_ADDRSTRLEN];
	uint16_t            id;
	bool				is_dgram;

	size_t            sent;
	size_t            received;

	double              rtt_min;
	double              rtt_max;
	double              rtt_sum;
	double              rtt_sum_sq;
}	t_ping_ctx;

typedef struct s_icmp_header
{
	uint8_t     type;
	uint8_t     code;
	uint16_t    checksum;
	uint16_t    identifier;
	uint16_t    sequence;
}	t_icmp_header;

typedef struct s_icmp_packet
{
	t_icmp_header   header;
	uint8_t         payload[DEFAULT_PAYLOAD_SIZE];

}	t_icmp_packet;

uint64_t get_time_us(void)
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

void print_initial_log(t_ping_ctx* ctx)
{
	printf(
		"PING %s (%s): %d data bytes\n",
		ctx->config.destination,
		ctx->ip_str,
		DEFAULT_PAYLOAD_SIZE
	);
}

void    init_payload(uint8_t *payload, t_ping_config *config) {
    for (size_t i = 0; i < DEFAULT_PAYLOAD_SIZE; i++) {
        if (config->pattern_len == 0) {
            payload[i] = (uint8_t)i;
        } else {
            payload[i] = config->pattern[i % config->pattern_len];
        }
    }
}

void    init_icmp_packet(uint8_t *packet, t_ping_ctx *ctx) 
{
	memset(packet, 0, ICMP_PACKET_SIZE);

    packet[ICMP_TYPE_OFFSET] = 8;
    packet[ICMP_CODE_OFFSET] = 0;

    uint16_t net_id = htons(ctx->id);

    memcpy(packet + ICMP_ID_OFFSET, &net_id, sizeof(net_id));
    
    init_payload(packet + ICMP_PAYLOAD_OFFSET, &ctx->config);
}

uint16_t    icmp_checksum(uint8_t *buf, size_t len) {
    uint32_t    sum = 0;
    size_t      i = 0;

    while (i + 1 < len) {
        sum += ((uint32_t)buf[i] << 8) | buf[i + 1];
        i += 2;
    }

    // padding the straggler byte and adding it
    if (i < len) {
        sum += (uint32_t)buf[i] << 8;
    }

    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return (uint16_t)~sum;
}

void    prepare_icmp_packet(uint8_t *packet, const t_ping_ctx *ctx) {
    uint16_t    sequence = htons((uint16_t)ctx->sent);
    // no need to convert to network order since timestamp isn't protocol required and lives in payload
    uint64_t    timestamp = get_time_us();

    memcpy(packet + ICMP_SEQ_OFFSET, &sequence, sizeof(sequence));
    memcpy(packet + ICMP_PAYLOAD_OFFSET, &timestamp, sizeof(timestamp));

    // new checksum shouldn't include old checksum
    memset(packet + ICMP_CHECKSUM_OFFSET, 0, 2);

    uint16_t checksum = htons(icmp_checksum(packet, ICMP_PACKET_SIZE));

    memcpy(packet + ICMP_CHECKSUM_OFFSET, &checksum, sizeof(checksum));
}

int send_icmp_packet(t_ping_ctx *ctx, uint8_t *packet) {
    prepare_icmp_packet(packet, ctx);

    ssize_t bytes_sent = sendto(
        ctx->sock,
        packet,
        ICMP_PACKET_SIZE,
        0,
        ctx->res->ai_addr,
        ctx->res->ai_addrlen
    );

    if (bytes_sent == -1) {
        perror("ft_ping: sendto");
        return (-1);
    }
    return (0);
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
	ctx.config.interval_us = DEFAULT_INTERVAL_US;
	ctx.config.destination = argv[1];
    ctx.id = (uint16_t)getpid();

	ctx.res = resolve_host(ctx.config.destination);
    if (ctx.res == NULL) {
        return (1);
    }

	// extract the ip string from FQDNs (used for logs)
	inet_ntop(AF_INET, &(((struct sockaddr_in *)ctx.res->ai_addr)->sin_addr), ctx.ip_str, INET_ADDRSTRLEN);

    // print initial log
    printf("PING %s (%s): %d data bytes\n", ctx.config.destination, ctx.ip_str, DEFAULT_PAYLOAD_SIZE);

    uint8_t packet[ICMP_PACKET_SIZE];
    init_icmp_packet(packet, &ctx);

	ctx.sock = socket(ctx.res->ai_family, ctx.res->ai_socktype, ctx.res->ai_protocol);
	if (ctx.sock < 0) {
		perror("ft_ping: socket");
		freeaddrinfo(ctx.res);
		return (1);
	}


    if (send_icmp_packet(&ctx, packet) == -1) {
        freeaddrinfo(ctx.res);
        return (1);
    }
    return (0);
}