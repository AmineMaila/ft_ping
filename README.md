# ft_ping

A small IPv4 ping utility written in C. It checks whether a host replies and measures how long each round trip takes.

## Build and run

On Linux with GCC and Make installed, try two pings to your own machine.

```sh
make
sudo ./ft_ping -c 2 127.0.0.1
```

`sudo` gives the program permission to open a raw socket. Without `-c`, press Ctrl+C to stop and print the summary.

Example output (illustrative timings)

```text
PING 127.0.0.1 (127.0.0.1): 56 data bytes
64 bytes from 127.0.0.1: icmp_seq=0 ttl=64 time=0.042 ms
64 bytes from 127.0.0.1: icmp_seq=1 ttl=64 time=0.038 ms
--- 127.0.0.1 ping statistics ---
2 packets transmitted, 2 packets received, 0% packet loss
round-trip min/avg/max/stddev = 0.038/0.040/0.042/0.002 ms
```

## How it works

ICMP is a protocol for network diagnostics. When a host answers an Echo Request, it sends back the same payload.

```mermaid
sequenceDiagram
    participant P as ft_ping
    participant H as Host
    P->>H: Echo Request (type 8, code 0)
    H-->>P: Echo Reply (type 0, code 0)
```

### Inside the 64-byte ICMP message

![ICMP Echo packet layout showing type, code, checksum, identifier, sequence number and data](https://www.researchgate.net/profile/Md-Nazmul-Islam-2/publication/316727741/figure/fig5/AS:614213521268736@1523451323001/CMP-packet-structure.png)

The identifier and sequence number (`icmp_seq`) match a reply to a request. The checksum covers the entire ICMP message and helps detect corruption.

[ft_ping](src/packet.c) writes the send time into the first 8 bytes of the 56-byte payload. When the reply arrives, it subtracts that timestamp from the current time to get the round-trip `time`. The reply’s `ttl` comes from the separate IPv4 header and drops by one at each router.

## Help

```text
$ ./ft_ping --help
Usage: ft_ping [OPTION...] HOST
Send ICMP Echo Requests to a network host.

  -c, --count=NUMBER       stop after sending NUMBER packets
  -f, --flood              flood ping (root only)
  -i, --interval=NUMBER    wait NUMBER seconds between packets
  -l, --preload=NUMBER     send NUMBER packets immediately
                           before resuming normal mode (root only)
  -p, --pattern=PATTERN    fill ICMP payload with a hexadecimal pattern
      --ttl=NUMBER         set the IP time-to-live (1-255)
  -v, --verbose            verbose output
  -W, --linger=NUMBER      number of seconds to wait for responses
  -h, -?, --help           display this help and exit
```
