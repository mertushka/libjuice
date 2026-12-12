#include "test/bind.c"
#include <assert.h>

static void send_local(socket_t sender, socket_t receiver, int family) {
	addr_record_t dest;
	assert(udp_get_local_addr(receiver, family, &dest) == 0);
	assert(dest.addr.ss_family == family);
	assert(udp_sendto(sender, "J", 1, &dest) == 1);
}

static void receive_local(socket_t s) {
	struct pollfd p = {s, POLLIN, 0};
	assert(poll(&p, 1, 500) == 1 && (p.revents & POLLIN));
	char c = 0;
	addr_record_t source;
	assert(udp_recvfrom(s, &c, 1, &source) == 1 && c == 'J');
}

int main(void) {
	juice_set_log_level(JUICE_LOG_LEVEL_NONE);
	int occupied = test_occupied_ipv4_port();
	const udp_socket_config_t v4 = {.bind_address = "0.0.0.0"};
	const udp_socket_config_t any = {0};
	socket_t held[150];
	uint16_t ports[150];
	for (int i = 0; i < 150; i++) {
		held[i] = udp_create_socket(&v4);
		assert(held[i] != INVALID_SOCKET);
		ports[i] = udp_get_port(held[i]);
		assert(ports[i] != 0);
	}
	int overlaps = 0;
	int v6 = 0;
	for (int i = 0; i < 4000; ++i) {
		socket_t s = udp_create_socket(&any);
		assert(s != INVALID_SOCKET);
		uint16_t port = udp_get_port(s);
		assert(port != 0);
		socket_t recipient = s;
		for (int j = 0; j < 150; ++j) {
			if (port == ports[j]) {
				recipient = held[j];
				break;
			}
		}
		send_local(s, s, AF_INET);
		receive_local(recipient);
		if (recipient != s)
			++overlaps;
		if (udp_get_family(s) == AF_INET6) {
			send_local(s, s, AF_INET6);
			receive_local(s);
			++v6;
		}
		closesocket(s);
	}
	for (int i = 0; i < 150; ++i)
		closesocket(held[i]);
	printf("Occupied fixed port rejected: %s\n", occupied ? "no" : "yes");
	printf("IPv4 datagrams received by unrelated listener: %d/4000\n", overlaps);
	printf("IPv6 loopback deliveries: %d/4000\n", v6);
	return occupied || overlaps || v6 != 4000;
}
