FROM debian:bookworm

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential sudo gdb valgrind strace tcpdump \
        iproute2 dnsutils ca-certificates wget netbase \
    && rm -rf /var/lib/apt/lists/*

# Reference ping: inetutils 2.0 built from GNU source
# (-fcommon: this old release predates GCC 10's -fno-common default)
RUN cd /tmp \
    && wget https://ftp.gnu.org/gnu/inetutils/inetutils-2.0.tar.gz \
    && tar -xzf inetutils-2.0.tar.gz \
    && cd inetutils-2.0 \
    && ./configure --disable-servers --disable-clients --enable-ping CFLAGS="-g -O2 -fcommon" \
    && make \
    && install -m 755 ping/ping /usr/local/bin/ping \
    && rm -rf /tmp/inetutils-2.0*

# Normal user with passwordless sudo (test container only)
RUN useradd -m -s /bin/bash dev \
    && echo 'dev ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/dev \
    && chmod 0440 /etc/sudoers.d/dev

USER dev
WORKDIR /home/dev
CMD ["sleep", "infinity"]