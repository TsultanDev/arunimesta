#include <cstdlib>
#include <print>
#include <utility>


import aru;

int main() {
	std::println(stdout, "Hello, Arunimesta!");
	auto windowResult = winaru::createWindow("My Window", 800, 600);
	if (!windowResult) {
		std::println(stderr, "Failed to create window: {}", static_cast<uint32_t>(windowResult.error().code));
		return EXIT_FAILURE;
	}

	auto instanceResult = renaru::createInstance("My Vulkan Instance", renaru::makeVersion(1, 0, 0));
	if (!instanceResult) {
		std::println(stderr, "Failed to create Vulkan instance: {}", static_cast<uint32_t>(instanceResult.error().code));
		return EXIT_FAILURE;
	}

	while (windowResult->isOpen()) {
		windowResult->pollEvents();
	}
	return EXIT_SUCCESS;
}
