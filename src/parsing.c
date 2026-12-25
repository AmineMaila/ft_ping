#include "../include/ping.h"
#include <getopt.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <unistd.h>
#include <limits.h>
#include <string.h>

static bool parse_uint(
    const char *arg,
    unsigned long min,
    unsigned long max,
    unsigned long *result
)
{
    char            *end;
    unsigned long   value;

    if (!*arg || strspn(arg, "0123456789") != strlen(arg))
        return false;

    errno = 0;
    value = strtoul(arg, &end, 10);

    if (errno == ERANGE || *end || value < min || value > max)
        return false;

    *result = value;
    return true;
}

static bool parse_interval(const char *arg, uint64_t *result)
{
    char    *end;
    double  seconds;

    if (!*arg || strspn(arg, "0123456789.") != strlen(arg))
        return false;

    errno = 0;
    seconds = strtod(arg, &end);

    if (errno == ERANGE || end == arg || *end
        || !isfinite(seconds)
        || seconds < 0.01
        || seconds > INT_MAX)
        return false;

    *result = (uint64_t)(seconds * 1000000.0);
    return true;
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool    parse_pattern(const char *arg, t_ping_config *config)
{
    size_t  i = 0;
    size_t  j = 0;
    size_t  len = strlen(arg);
    int     byte;
    int     low;

    if (len == 0 || len > MAX_PATTERN_SIZE * 2)
        return false;

    while (i < len) {
        byte = hex_value(arg[i++]);

        if (byte == -1)
            return false;

        if (i < len)
        {
            low = hex_value(arg[i++]);

            if (low == -1)
                return false;
            
            byte = (byte << 4) | low;
        }
        config->pattern[j++] = (uint8_t)byte;
    }
	config->pattern_len = j;
    return true;
}

static int invalid_value(const char *arg)
{
    fprintf(stderr, "ft_ping: invalid value: '%s'\n", arg);
    return -1;
}

# define TTL_OPT 255

int parse_args(int argc, char **argv, t_ping_config *config)
{
    const struct option options[] = {
        {"help",     no_argument,       NULL, 'h'},
        {"verbose",  no_argument,       NULL, 'v'},
        {"flood",    no_argument,       NULL, 'f'},
        {"count",    required_argument, NULL, 'c'},
        {"preload",  required_argument, NULL, 'l'},
        {"interval", required_argument, NULL, 'i'},
        {"linger",   required_argument, NULL, 'W'},
        {"pattern",  required_argument, NULL, 'p'},
        {"ttl",      required_argument, NULL, TTL_OPT},
        {0, 0, 0, 0}
    };

    int             opt;
    unsigned long   value;

    opterr = 0;

    while ((opt = getopt_long(argc, argv,
                ":hvfc:l:i:W:p:", options, NULL)) != -1)
    {
        switch (opt)
        {
            case 'h':
                print_help();
				exit(0);

            case 'v':
                config->verbose = true;
                break;

            case 'f':
                config->flood = true;
                break;

            case 'c':
                if (!parse_uint(optarg, 1, INT_MAX, &value))
                    return invalid_value(optarg);
                config->count = (size_t)value;
                break;

            case 'l':
                if (!parse_uint(optarg, 0, INT_MAX, &value))
                    return invalid_value(optarg);
                config->preload = (size_t)value;
                break;

            case 'i':
                if (!parse_interval(optarg, &config->interval_us))
                    return invalid_value(optarg);
                config->interval_set = true;
                break;

            case 'W':
                if (!parse_uint(optarg, 0, INT_MAX, &value))
                    return invalid_value(optarg);
                config->linger_us = (uint64_t)value * 1000000;
                break;

            case 'p':
                if (!parse_pattern(optarg, config))
					fprintf("");
                    return invalid_value(optarg);
                break;

            case TTL_OPT:
                if (!parse_uint(optarg, 1, 255, &value))
                    return invalid_value(optarg);
                config->ttl = (int)value;
                break;

            case ':':
                fprintf(stderr, "ft_ping: missing option argument\n");
                return -1;

            case '?':
                if (optopt == '?')
                {
                    print_help();
                    exit(0);
                }
				if (optopt)
                	fprintf(stderr, "ft_ping: invalid option -- '%c'\n", optopt);
				else
                	fprintf(stderr, "ft_ping: unrecognized option -- '%s'\n", argv[optind - 1]);
				fprintf(stderr, "Try 'ft_ping -?' for more information.\n");
                return -1;
        }
    }

    if (optind == argc)
    {
        fprintf(stderr, "ft_ping: missing host operand\n");
		fprintf(stderr, "Try 'ft_ping -?' for more information.\n");
        return -1;
    }

    config->destination = argv[optind];
    return 0;
}

int validate_config(t_ping_config *config)
{
    if (config->flood && config->interval_set)
    {
        fprintf(stderr, "ft_ping: -f and -i are incompatible\n");
        return -1;
    }

    if ((config->flood || config->preload > 0) && getuid() != 0)
    {
        fprintf(stderr, "ft_ping: operation requires root privileges\n");
        return -1;
    }

    if (config->count != 0 && config->preload > config->count)
        config->preload = config->count;

    if (config->flood)
        config->interval_us = FLOOD_INTERVAL_US;

    return 0;
}