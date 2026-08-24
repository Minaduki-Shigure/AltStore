#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef ALTSTORE_PATCHED_SOCKET_SOURCE
#error ALTSTORE_PATCHED_SOCKET_SOURCE must name the generated socket.c
#endif

int altstore_test_getifaddrs(struct ifaddrs **interfaces);
void altstore_test_freeifaddrs(struct ifaddrs *interfaces);

#define getifaddrs altstore_test_getifaddrs
#define freeifaddrs altstore_test_freeifaddrs
#include ALTSTORE_PATCHED_SOCKET_SOURCE
#undef getifaddrs
#undef freeifaddrs

static struct ifaddrs test_interfaces[3];
static struct sockaddr_in6 test_addresses[3];

int altstore_test_getifaddrs(struct ifaddrs **interfaces)
{
	*interfaces = test_interfaces;
	return 0;
}

void altstore_test_freeifaddrs(struct ifaddrs *interfaces)
{
	(void)interfaces;
}

static void configure_interface(size_t position, const char *name, const char *address, uint32_t scope_id)
{
	struct ifaddrs *interface = &test_interfaces[position];
	struct sockaddr_in6 *socket_address = &test_addresses[position];

	memset(interface, 0, sizeof(*interface));
	memset(socket_address, 0, sizeof(*socket_address));
	interface->ifa_name = (char *)name;
	interface->ifa_flags = IFF_UP | IFF_RUNNING;
	interface->ifa_addr = (struct sockaddr *)socket_address;
	interface->ifa_next = position + 1 < 3 ? &test_interfaces[position + 1] : NULL;
	socket_address->sin6_family = AF_INET6;
	socket_address->sin6_scope_id = scope_id;

	if (inet_pton(AF_INET6, address, &socket_address->sin6_addr) != 1) {
		fprintf(stderr, "invalid test address: %s\n", address);
		exit(2);
	}
}

int main(void)
{
	struct sockaddr_in6 device_address;
	int32_t result;

	configure_interface(0, "utun1", "fe80::15", 15);
	configure_interface(1, "utun2", "fe80::16", 16);
	configure_interface(2, "en0", "fe80::11", 11);

	memset(&device_address, 0, sizeof(device_address));
	device_address.sin6_family = AF_INET6;
	device_address.sin6_scope_id = 11;
	if (inet_pton(AF_INET6, "fe80::1234", &device_address.sin6_addr) != 1) {
		return 2;
	}

	result = _sockaddr_in6_scope_id(&device_address);
	if (result != 11) {
		fprintf(stderr, "expected en0 scope_id 11, got %d\n", result);
		return 1;
	}

	printf("scope_id regression passed: [15, 16, 11] -> %d\n", result);
	return 0;
}
