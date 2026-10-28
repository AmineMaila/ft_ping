#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <stdio.h>

int main(int argc, char **argv) {
	if (argc == 1) {
		printf("ft_ping: missing host operand\n"
			"Try 'ft_ping -?' for more information.\n");
		return 1;
	}

	struct addrinfo hints, *res;

	memset(&hints, 0, sizeof(hints));

	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_RAW;
	hints.ai_protocol = IPPROTO_ICMP;


	int status = getaddrinfo(argv[1], NULL, &hints, &res);

	if (status != 0) {
		fprintf(stderr, "ft_ping: getaddrinfo: error: %s\n", gai_strerror(status));
		return 1;
	}

	struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
	char ip_str[INET_ADDRSTRLEN];

	inet_ntop(AF_INET, &(ipv4->sin_addr), ip_str, INET_ADDRSTRLEN);

	printf("%s\n", ip_str);
}