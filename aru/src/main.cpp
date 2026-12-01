#include <print>
import aru;

#include <cstdio>
#include <cstdlib>

int main() {
    auto windowResult = winaru::Window::create("Arunimesta", 800, 600);
    if (!windowResult)
    {
        if (windowResult.error().code == winaru::Error::Code::eSystemInitializeFailed)
        {
            std::println("Aru: {}", windowResult.error().message);
        }
    }
    const auto window = std::move(windowResult.value());
    while (window->isOpen())
    {
        window->pollEvents();
    }


    return 0;
}
