#include <cstdlib>
#include <print>
#include <utility>


import aru;

int main() {
	std::println(stdout, "Hello, Arunimesta!");
	auto window_result = winaru::createWindow("My Window", 800, 600);
	if (!window_result) {
		std::println(stderr, "Failed to create window: {}", static_cast<uint32_t>(window_result.error().code));
		return EXIT_FAILURE;
	}

	while (window_result->isOpen()) {
		window_result->pollEvents();
	}
	return EXIT_SUCCESS;
}
