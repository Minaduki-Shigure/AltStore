#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef LIBIMOBILEDEVICE_SOCKET_SOURCE
#error LIBIMOBILEDEVICE_SOCKET_SOURCE must name the socket.c under test
#endif

int scope_test_getifaddrs(struct ifaddrs **interfaces);
void scope_test_freeifaddrs(struct ifaddrs *interfaces);

#define getifaddrs scope_test_getifaddrs
#define freeifaddrs scope_test_freeifaddrs
#include LIBIMOBILEDEVICE_SOCKET_SOURCE
#undef getifaddrs
#undef freeifaddrs

#define TEST_INTERFACE_COUNT 3

static struct ifaddrs test_interfaces[TEST_INTERFACE_COUNT];
static struct sockaddr_in6 test_addresses[TEST_INTERFACE_COUNT];

int scope_test_getifaddrs(struct ifaddrs **interfaces)
{
	*interfaces = test_interfaces;
	return 0;
}

void scope_test_freeifaddrs(struct ifaddrs *interfaces)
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
	interface->ifa_next = position + 1 < TEST_INTERFACE_COUNT ? &test_interfaces[position + 1] : NULL;
	socket_address->sin6_family = AF_INET6;
	socket_address->sin6_scope_id = scope_id;

	if (inet_pton(AF_INET6, address, &socket_address->sin6_addr) != 1) {
		fprintf(stderr, "invalid test interface address: %s\n", address);
		exit(2);
	}
}

static int run_case(const char *name, const char *const interface_addresses[TEST_INTERFACE_COUNT],
	const char *device_address, uint32_t requested_scope_id, int32_t expected_scope_id)
{
	static const char *const interface_names[TEST_INTERFACE_COUNT] = { "utun1", "utun2", "en0" };
	static const uint32_t interface_scope_ids[TEST_INTERFACE_COUNT] = { 15, 16, 11 };
	struct sockaddr_in6 address;
	int32_t result;
	size_t index;

	for (index = 0; index < TEST_INTERFACE_COUNT; index++) {
		configure_interface(index, interface_names[index], interface_addresses[index], interface_scope_ids[index]);
	}

	memset(&address, 0, sizeof(address));
	address.sin6_family = AF_INET6;
	address.sin6_scope_id = requested_scope_id;
	if (inet_pton(AF_INET6, device_address, &address.sin6_addr) != 1) {
		fprintf(stderr, "invalid test device address: %s\n", device_address);
		return 2;
	}

	result = _sockaddr_in6_scope_id(&address);
	if (result != expected_scope_id) {
		fprintf(stderr, "FAIL %s: expected %d, got %d\n", name, expected_scope_id, result);
		return 1;
	}

	printf("PASS %s: scope_id %d\n", name, result);
	return 0;
}

int main(void)
{
	static const char *const distinct_addresses[TEST_INTERFACE_COUNT] = {
		"fe80::101", "fe80::102", "fe80::103"
	};
	static const char *const matching_addresses[TEST_INTERFACE_COUNT] = {
		"fe80::1234", "fe80::1234", "fe80::1234"
	};
	static const char *const ordered_control_addresses[TEST_INTERFACE_COUNT] = {
		"fe80::201", "fe80::202", "fe80::203"
	};
	int failures = 0;

	failures += run_case("fallback candidate", distinct_addresses, "fe80::abcd", 11, 11);
	failures += run_case("matching address", matching_addresses, "fe80::1234", 11, 11);
	failures += run_case("first candidate control", ordered_control_addresses, "fe80::abcd", 15, 15);

	if (failures != 0) {
		fprintf(stderr, "%d scope_id regression case(s) failed\n", failures);
		return 1;
	}

	printf("scope_id regression suite passed\n");
	return 0;
}
