#include "../include/ping.h"
#include <stdio.h>
#include <poll.h>
#include <errno.h>

volatile sig_atomic_t g_running = 1;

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

    ctx->sent++;

    return (0);
}

int recv_icmp_packet(int fd, uint8_t *buf, size_t capacity, struct sockaddr_in *source) {
    socklen_t addrlen = sizeof(*source);

    ssize_t bytes_received = recvfrom(
        fd,
        buf,
        capacity,
        0,
        (struct sockaddr *)source,
        &addrlen
    );

    if (bytes_received == -1) {
        perror("ft_ping: recvfrom");
    }

    return bytes_received;
}

int	get_poll_timeout(uint64_t deadline) {
	uint64_t now = get_time_us();

	if (now >= deadline) {
		return 0;
	}

	uint64_t remaining = deadline - now;

	uint64_t ms = (remaining + 999) / 1000;

	if (ms > INT32_MAX) {
		return INT32_MAX;
	}

	return (int)ms;
}


int	run(t_ping_ctx *ctx, uint8_t *packet) {
    bool            lingering = false;
    uint64_t        linger_until = 0;
    struct pollfd   fds[1];
    uint8_t         buffer[RECV_BUFFER_SIZE];
    uint64_t        next_send_at = get_time_us();

    fds[0].fd = ctx->sock;
    fds[0].events = POLLIN;

    while (g_running) {
        uint64_t    now = get_time_us();

        if (lingering &&
            (ctx->received >= ctx->sent || now >= linger_until)) {

			break;
		}

        if (!lingering && now >= next_send_at) {
            if (send_icmp_packet(ctx, packet) == -1) {
                return -1;
            }
            now = get_time_us();

            if (ctx->config.count != 0
                && ctx->sent >= ctx->config.count) {
                lingering = true;
                linger_until = now + ctx->config.linger_us;
            }
            else {

                next_send_at = now + ctx->config.interval_us;
			}
        }

        uint64_t deadline = lingering ? linger_until : next_send_at;
        int status = poll(fds, 1, get_poll_timeout(deadline));

        if (status == -1) {
			if (errno = EINTR) {
				continue;
			}
            perror("ft_ping: poll");
            return -1;
        } else if (status > 0) {
            struct sockaddr_in source;
            ssize_t bytes_received = recv_icmp_packet(
                fds[0].fd,
                buffer,
                RECV_BUFFER_SIZE,
                &source
            );
			printf("%ld bytes\n", bytes_received);
            // print log
        }
    }
    return 0;
}