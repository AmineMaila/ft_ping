#ifndef PING_H
# define PING_H

# include <stdbool.h>
# include <stddef.h>
# include <stdint.h>
# include <netdb.h>
# include <netinet/in.h>
# include <signal.h>

# define DEFAULT_INTERVAL_US 1000000
# define FLOOD_INTERVAL_US   10000
# define DEFAULT_LINGER_US   10000000
# define MAX_PATTERN_SIZE    16

#define IPV4_VERSION_IHL_OFFSET  0
#define IPV4_TOTAL_LEN_OFFSET    2
#define IPV4_TTL_OFFSET          8
#define IPV4_PROTOCOL_OFFSET     9
#define IPV4_SRC_OFFSET          12
#define IPV4_DST_OFFSET          16

# define ICMP_TYPE_OFFSET      0
# define ICMP_CODE_OFFSET      1
# define ICMP_CHECKSUM_OFFSET  2
# define ICMP_ID_OFFSET        4
# define ICMP_SEQ_OFFSET       6
# define ICMP_PAYLOAD_OFFSET   8

# define IPV4_HEADER_SIZE 		20
# define ICMP_HEADER_SIZE 		8
# define ICMP_MINLEN			8
# define ICMP_PACKET_SIZE 		(ICMP_HEADER_SIZE + PAYLOAD_SIZE)
# define SEQUENCE_COUNT 		65536
# define RECV_BUFFER_SIZE 		65535
# define PAYLOAD_SIZE			56

typedef struct s_icmp_view
{
    size_t          icmp_len;
    struct in_addr  source;
    uint8_t         ttl;
    const uint8_t   *icmp;
} t_icmp_view;

typedef struct s_ping_error
{
    uint8_t     type;
    uint8_t     code;
    uint16_t    sequence;
}   t_ping_error;

typedef struct s_ping_reply
{
    uint64_t        timestamp;
    size_t          icmp_len;
    uint16_t        sequence;
    uint16_t        id;
    uint8_t         ttl;
} t_ping_reply;

typedef struct s_ping_config
{
	bool        verbose;
	bool        flood;
	bool		interval_set;

	size_t      count;
	size_t      preload;
	uint64_t    interval_us;
    uint64_t    linger_us;
    uint8_t     ttl;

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

	size_t              sent;
	size_t              received;
    bool                seen[SEQUENCE_COUNT];
    bool                answered[SEQUENCE_COUNT];
    size_t              duplicates;
    size_t              answers;

	double              rtt_min;
	double              rtt_max;
	double              rtt_sum;
	double              rtt_sum_sq;
}	t_ping_ctx;

extern volatile sig_atomic_t g_running;

struct addrinfo *resolve_host(const char* hostname);
uint64_t        get_time_us(void);
void            print_initial_log(t_ping_ctx* ctx);
void            init_icmp_packet(uint8_t *packet, t_ping_ctx *ctx);
uint16_t        icmp_checksum(uint8_t *buf, size_t len);
void            prepare_icmp_packet(uint8_t *packet, const t_ping_ctx *ctx);
void            init_payload(uint8_t *payload, t_ping_config *config);
int             run(t_ping_ctx *ctx, uint8_t *packet);
void			process_icmp_packet(t_ping_ctx *ctx, uint8_t *buffer, size_t buflen);
void   			print_stats(t_ping_ctx *ctx);
void            mark_answered(t_ping_ctx *ctx, uint16_t sequence);
int             validate_config(t_ping_config *config);
int             parse_args(int argc, char **argv, t_ping_config *config);
void            print_help(void);
void			dump_icmp_error(t_icmp_view *view);

#endif