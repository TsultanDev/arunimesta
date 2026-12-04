#include <cstdlib>
#include <print>
#include <utility>

#include <vulkan/vulkan_core.h>

import aru;

int main() {
    auto windowResult = winaru::Window::create("Arunimesta", 800, 600);
    if (!windowResult) {
        std::println("Aru: {}", windowResult.error().message);
        return EXIT_FAILURE;
    }

    const auto window = std::move(windowResult.value());

#ifndef NDEBUG
    std::println("Aru: Window created ({}x{}): {}", window->width(), window->height(), window->title());
#endif

    auto instanceResult = renaru::Instance::create(
        ARUNIMESTA_NAME,
        VK_MAKE_API_VERSION(
            0,
            ARUNIMESTA_VERSION_MAJOR,
            ARUNIMESTA_VERSION_MINOR,
            ARUNIMESTA_VERSION_PATCH
        )
    );
    if (!instanceResult) {
        std::println("Aru: {}", instanceResult.error().message);
        return EXIT_FAILURE;
    }

    const auto instance = std::move(instanceResult.value());

#ifndef NDEBUG
    std::println(
        "Aru: Vulkan instance created (API {}.{}.{})",
        VK_API_VERSION_MAJOR(instance->apiVersion()),
        VK_API_VERSION_MINOR(instance->apiVersion()),
        VK_API_VERSION_PATCH(instance->apiVersion())
    );
#endif

    auto surfaceResult = instance->createSurface(window);
    if (!surfaceResult) {
        std::println("Aru: {}", surfaceResult.error().message);
        return EXIT_FAILURE;
    }

    const auto surface = std::move(surfaceResult.value());

#ifndef NDEBUG
    std::println("Aru: Vulkan surface created");
#endif

    auto adapterResult = instance->requestAdapter(&surface);
    if (!adapterResult) {
        std::println("Aru: {}", adapterResult.error().message);
        return EXIT_FAILURE;
    }

    const auto adapter = std::move(adapterResult.value());

#ifndef NDEBUG
    std::println(
        "Aru: Vulkan adapter selected: {} (API {}.{}.{}, queue families: {}, surface: {})",
        adapter->deviceName(),
        VK_API_VERSION_MAJOR(adapter->deviceVersion()),
        VK_API_VERSION_MINOR(adapter->deviceVersion()),
        VK_API_VERSION_PATCH(adapter->deviceVersion()),
        adapter->queueFamilyProperties().size(),
        adapter->supportSurface()
    );
#endif

    auto deviceResult = adapter->createDevice();
    if (!deviceResult) {
        std::println("Aru: {}", deviceResult.error().message);
        return EXIT_FAILURE;
    }

    const auto device = std::move(deviceResult.value());

#ifndef NDEBUG
    std::println("Aru: Vulkan device created");
#endif

    auto queueResult = device->requestQueue(renaru::QueueType::eSwapchain);
    if (!queueResult) {
        std::println("Aru: {}", queueResult.error().message);
        return EXIT_FAILURE;
    }

    const auto queue = std::move(queueResult.value());

#ifndef NDEBUG
    std::println("Aru: Vulkan swapchain queue acquired (family {})", queue->familyIndex());
#endif

    while (window->isOpen()) {
        window->pollEvent();
    }

    return EXIT_SUCCESS;
}
