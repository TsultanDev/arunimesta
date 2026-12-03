#include <cstdlib>
#include <print>
#include <utility>

import aru;

int main() {
    auto windowResult = winaru::Window::create("Arunimesta", 800, 600);
    if (!windowResult) {
        std::println("Aru: {}", windowResult.error().message);
        return EXIT_FAILURE;
    }

    auto window = std::move(windowResult.value());

#ifndef NDEBUG
    std::println("Aru: Window created ({}x{}): {}", window->width(), window->height(), window->title());
#endif

    while (window->isOpen()) {
        window->pollEvents();
    }

    return EXIT_SUCCESS;
}
