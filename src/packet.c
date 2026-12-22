#include <string.h>
#include "../include/ping.h"

void    init_payload(uint8_t *payload, t_ping_config *config)
{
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

uint16_t    icmp_checksum(uint8_t *buf, size_t len)
{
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

void    prepare_icmp_packet(uint8_t *packet, const t_ping_ctx *ctx)
{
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