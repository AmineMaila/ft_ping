#include "../include/ping.h"
#include <stdio.h>
#include <unistd.h>
#include <poll.h>
#include <errno.h>
#include <string.h>

volatile sig_atomic_t g_running = 1;

int send_icmp_packet(t_ping_ctx *ctx, uint8_t *packet)
{
    prepare_icmp_packet(packet, ctx);

    ssize_t bytes_sent = sendto(
        ctx->sock,
        packet,
        ICMP_PACKET_SIZE,
        0,
        ctx->res->ai_addr,
        ctx->res->ai_addrlen
    );

    if (bytes_sent == -1)
	{
        perror("ft_ping: sending packet");
        return (-1);
    }

	if (ctx->config.flood)
		write(1, ".", 1);

    // reset element in case of overflow
    ctx->answered[(uint16_t)ctx->sent] = false;
    ctx->seen[(uint16_t)ctx->sent] = false;
    ctx->sent++;

    return (0);
}

int recv_icmp_packet(int fd, uint8_t *buf, size_t capacity)
{

    ssize_t bytes_received = recvfrom(
        fd,
        buf,
        capacity,
        0,
        NULL,
        NULL
    );

    if (bytes_received == -1 && errno != EINTR)
        perror("ft_ping: receiving packet");

    return bytes_received;
}

int	get_poll_timeout(uint64_t deadline)
{
	uint64_t now = get_time_us();

	if (now >= deadline)
		return 0;

	uint64_t remaining = deadline - now;

	uint64_t ms = (remaining + 999) / 1000;

	if (ms > INT32_MAX)
		return INT32_MAX;

	return (int)ms;
}

int    preload(t_ping_ctx *ctx, uint8_t *packet)
{
    for (size_t i = 0; i < ctx->config.preload && g_running; i++)
    {
        if (send_icmp_packet(ctx, packet) == -1)
            return -1;
    }
    return 0;
}

int	run(t_ping_ctx *ctx, uint8_t *packet)
{
    bool            	lingering = false;
    uint64_t        	linger_until = 0;
    struct pollfd   	fds[1];
    uint8_t         	buffer[RECV_BUFFER_SIZE];
    uint64_t        	next_send_at = get_time_us();

    fds[0].fd = ctx->sock;
    fds[0].events = POLLIN;

    if (ctx->config.preload > 0)
    {
        preload(ctx, packet);
        if (ctx->config.count != 0 && ctx->sent >= ctx->config.count)
        {
            lingering = true;
            linger_until = get_time_us() + ctx->config.linger_us;
        }
    }

    while (g_running)
	{
        uint64_t now = get_time_us();
        if (lingering &&
            (ctx->answers >= ctx->sent || now >= linger_until))
			break;

        if (!lingering && now >= next_send_at) {
            if (send_icmp_packet(ctx, packet) == -1)
                return -1;
            now = get_time_us();

            if (ctx->config.count != 0
                && ctx->sent >= ctx->config.count)
			{
                lingering = true;
                linger_until = now + ctx->config.linger_us + ctx->config.interval_us;
            }
            else
			{
                next_send_at = now + ctx->config.interval_us;
			}
        }

        uint64_t deadline = lingering ? linger_until : next_send_at;
        int status = poll(fds, 1, get_poll_timeout(deadline));

        if (status == -1)
		{
			if (errno == EINTR)
				continue;
            perror("ft_ping: poll");
            return -1;
        }
		if (status > 0 && (fds[0].revents & POLLIN))
		{
            ssize_t bytes_received = recv_icmp_packet(
                fds[0].fd,
                buffer,
                RECV_BUFFER_SIZE
            );
			if (bytes_received == -1)
			{
				if (errno == EINTR)
					continue;
				return -1;
			}
			else if (bytes_received > 0)
				process_icmp_packet(ctx, buffer, (size_t)bytes_received);
        }
    }
    return 0;
}