# Network path

- Follow `../net-hub.in` into `net.in` and `network.in` for the device boundary, `netstack.in` for packets, and `dhcp.in` or `dns.in` for protocol parsing.
- Run the corresponding `scripts/check-network.sh`, `check-tcp.sh`, `check-dhcp.sh` or `check-dns.sh`. For untrusted lengths, include a truncated packet and check the parser stops at the received boundary.
