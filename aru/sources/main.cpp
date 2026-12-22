#include <cstdlib>
#include <print>
#include <expected>
#include <queue>

import aru;

int main() {
	std::println(stdout, "Hello, Arunimesta!");
	auto windowResult = winaru::createWindow("My Window", 800, 600);
	if (!windowResult) {
		std::println(stderr, "Failed to create window: {}", static_cast<uint32_t>(windowResult.error().code));
		return EXIT_FAILURE;
	}
	const auto window = std::move(windowResult.value());

	auto instanceResult = renaru::createInstance("My Vulkan Instance", renaru::makeVersion(1, 0, 0));
	if (!instanceResult) {
		std::println(stderr, "Failed to create Vulkan instance: {}", static_cast<uint32_t>(instanceResult.error().code));
		return EXIT_FAILURE;
	}
	auto instance = std::move(instanceResult.value());

	auto surfaceResult = instance->createSurface(window);
	if (!surfaceResult) {
		std::println(stderr, "Failed to create surface: {}", static_cast<uint32_t>(surfaceResult.error().code));
	}
	const auto surface = std::move(surfaceResult.value());

	std::queue<renaru::AdapterPriority> adapterPriorities{};
	adapterPriorities.emplace(&surface);
	adapterPriorities.emplace(renaru::AdapterType::Discrete);
	auto adapterResult = instance->requestAdapter(std::move(adapterPriorities));
	if (!adapterResult) {
		std::println(stderr, "Failed to request adapter: {}", static_cast<uint32_t>(adapterResult.error().code));
	}
	const auto adapter = std::move(adapterResult.value());
	auto deviceResult = adapter->createDevice("Main Device");
	if (!deviceResult) {
		std::println(stderr, "Failed to create device: {}", static_cast<uint32_t>(deviceResult.error().code));
	}
	const auto device = std::move(deviceResult.value());

	auto queuesResult = device->requestQueues({"Queue 1", "Queue 2", "Queue 3", "Queue 4", "Queue 5", "Queue 6", "Queue 7"});
	const auto queues = std::move(queuesResult.value());


	while (window->isOpen()) {
		window->pollEvents();
	}
	std::println(stdout, "Bye, Arunimesta!");
	return EXIT_SUCCESS;
}
