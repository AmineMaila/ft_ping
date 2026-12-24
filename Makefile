NAME            =       ft_ping

CC              =       gcc

CFLAGS          =       -Wall -Werror -Wextra

SRCS			= 		./src/main.c ./src/packet.c ./src/utils.c ./src/event_loop.c ./src/parse_icmp.c ./src/parsing.c

OBJS			= 		$(SRCS:.c=.o)

INCLUDE			=		./include/ping.h

all : $(NAME)

%.o : %.c $(INCLUDE)
	$(CC) $(CFLAGS) -c $< -o $@

$(NAME) : $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -lm -o $(NAME)

clean :
	rm -f $(OBJS)

fclean : clean
	rm -f $(NAME)

re : fclean all

.PHONY: all clean fclean re