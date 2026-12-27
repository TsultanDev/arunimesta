#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <thread>
#include <vector>

import aru;

namespace {
    using GetCurrentProcessIdFn            = uint32_t (*)();
    inline constexpr uint32_t maxFramesInFlight = 2u;

    enum class FrameOutcome : uint32_t {
        Presented     = 0,
        NeedsRecreate = 1,
        Failed        = 2
    };

    struct FrameSyncState {
        std::vector<aru::graphics::handle::CommandPool>     commandPools{};
        std::vector<aru::graphics::handle::CommandBuffer>   commandBuffers{};
        std::vector<aru::graphics::handle::BinarySemaphore> acquireSemaphores{};
        std::array<uint64_t, maxFramesInFlight>             slotTimelineValues{0u, 0u};
        uint64_t                                            nextTimelineValue{1u};
        uint32_t                                            slot{0u};
    };

    [[nodiscard]] aru::graphics::ClearColor computeClearColor(std::chrono::steady_clock::time_point startTime) noexcept {
        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
        return aru::graphics::ClearColor{
            .r = 0.08f + 0.07f * std::sin(elapsed * 1.1f),
            .g = 0.14f + 0.10f * std::sin(elapsed * 1.1f + 2.0943951f),
            .b = 0.24f + 0.14f * std::sin(elapsed * 1.1f + 4.1887902f),
            .a = 1.0f
        };
    }

    [[nodiscard]] bool initFrameSyncState(aru::graphics::handle::Device& device, FrameSyncState& frameState) {
        frameState.commandPools.reserve(maxFramesInFlight);
        frameState.commandBuffers.reserve(maxFramesInFlight);
        frameState.acquireSemaphores.reserve(maxFramesInFlight);

        for (uint32_t i = 0u; i < maxFramesInFlight; ++i) {
            auto poolResult = device.createCommandPool();
            if (!poolResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to create command pool {}: {}", i, poolResult.error().format());
                return false;
            }
            frameState.commandPools.push_back(poolResult.value());

            auto cmdResult = frameState.commandPools.back().allocateCommandBuffer();
            if (!cmdResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to allocate command buffer {}: {}", i, cmdResult.error().format());
                return false;
            }
            frameState.commandBuffers.push_back(cmdResult.value());

            auto semResult = device.createBinarySemaphore();
            if (!semResult.has_value()) {
                aru::base::logError("Sandbox", "Failed to create acquire semaphore {}: {}", i, semResult.error().format());
                return false;
            }
            frameState.acquireSemaphores.push_back(semResult.value());
        }

        return true;
    }

    [[nodiscard]] FrameOutcome renderFrame(
        aru::graphics::handle::Swapchain&         swapchain,
        const aru::graphics::handle::Queue&       graphicsQueue,
        const aru::graphics::handle::Queue&       presentQueue,
        const aru::graphics::handle::TimelineSemaphore& frameTimeline,
        FrameSyncState&                           frameState,
        const aru::graphics::ClearColor&          clearColor,
        bool&                                     needsRecreate
    ) {
        namespace base = aru::base;
        namespace gfx  = aru::graphics;

        const uint32_t slot = frameState.slot;

        if (frameState.slotTimelineValues[slot] > 0u) {
            const auto waitResult = frameTimeline.wait(frameState.slotTimelineValues[slot]);
            if (!waitResult.has_value()) {
                base::logError("Sandbox", "Timeline semaphore wait failed: {}", waitResult.error().format());
                return FrameOutcome::Failed;
            }
        }

        auto acquireResult = swapchain.acquireNextImage(frameState.acquireSemaphores[slot]);
        if (!acquireResult.has_value()) {
            base::logError("Sandbox", "acquireNextImage failed: {}", acquireResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::AcquiredImage acquired = acquireResult.value();
        if (acquired.status == gfx::SwapchainStatus::OutOfDate) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        bool suboptimalAcquire = (acquired.status == gfx::SwapchainStatus::Suboptimal);

        auto renderFinishedResult = swapchain.renderFinishedSemaphore(acquired.imageIndex);
        if (!renderFinishedResult.has_value()) {
            base::logError("Sandbox", "renderFinishedSemaphore failed: {}", renderFinishedResult.error().format());
            return FrameOutcome::Failed;
        }
        gfx::handle::BinarySemaphore renderFinished = renderFinishedResult.value();

        if (const auto resetResult = frameState.commandPools[slot].reset(); !resetResult.has_value()) {
            base::logError("Sandbox", "CommandPool reset failed: {}", resetResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::handle::CommandBuffer& cmd = frameState.commandBuffers[slot];
        if (const auto beginResult = cmd.begin(gfx::CommandBufferUsageFlag::OneTimeSubmit); !beginResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer begin failed: {}", beginResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::Undefined, gfx::ImageLayout::ColorAttachment); !barrierResult.has_value()) {
            base::logError("Sandbox", "Transition Undefined -> ColorAttachment failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        const gfx::ColorAttachmentDesc colorAttachment{
            .loadOp     = gfx::LoadOp::Clear,
            .storeOp    = gfx::StoreOp::Store,
            .clearColor = clearColor
        };
        if (const auto renderResult = cmd.beginSwapchainRendering(swapchain, acquired.imageIndex, colorAttachment); !renderResult.has_value()) {
            base::logError("Sandbox", "beginSwapchainRendering failed: {}", renderResult.error().format());
            return FrameOutcome::Failed;
        }
        cmd.endRendering();

        if (const auto barrierResult = cmd.transitionSwapchainImage(swapchain, acquired.imageIndex, gfx::ImageLayout::ColorAttachment, gfx::ImageLayout::PresentSrc); !barrierResult.has_value()) {
            base::logError("Sandbox", "Transition ColorAttachment -> PresentSrc failed: {}", barrierResult.error().format());
            return FrameOutcome::Failed;
        }

        if (const auto endResult = cmd.end(); !endResult.has_value()) {
            base::logError("Sandbox", "CommandBuffer end failed: {}", endResult.error().format());
            return FrameOutcome::Failed;
        }

        const uint64_t signalValue = frameState.nextTimelineValue;

        const std::array<gfx::handle::CommandBuffer, 1> cmdBuffers{cmd};
        const std::array<gfx::BinarySemaphoreOp, 1>     waitBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = frameState.acquireSemaphores[slot],
                .stage     = gfx::PipelineStageFlag::ColorAttachmentOutput
            }
        };
        const std::array<gfx::BinarySemaphoreOp, 1> signalBinary{
            gfx::BinarySemaphoreOp{
                .semaphore = renderFinished,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };
        const std::array<gfx::TimelineSemaphoreOp, 1> signalTimeline{
            gfx::TimelineSemaphoreOp{
                .semaphore = frameTimeline,
                .value     = signalValue,
                .stage     = gfx::PipelineStageFlag::AllCommands
            }
        };

        const gfx::QueueSubmitDesc submitDesc{
            .commandBuffers           = std::span{cmdBuffers},
            .waitBinarySemaphores     = std::span{waitBinary},
            .signalBinarySemaphores   = std::span{signalBinary},
            .signalTimelineSemaphores = std::span{signalTimeline}
        };

        if (const auto submitResult = graphicsQueue.submit(submitDesc); !submitResult.has_value()) {
            base::logError("Sandbox", "graphicsQueue.submit failed: {}", submitResult.error().format());
            return FrameOutcome::Failed;
        }

        const std::array<gfx::handle::BinarySemaphore, 1> presentWaits{renderFinished};
        const gfx::QueuePresentDesc                       presentDesc{
            .swapchain      = &swapchain,
            .imageIndex     = acquired.imageIndex,
            .waitSemaphores = std::span{presentWaits}
        };

        const auto presentResult = presentQueue.present(presentDesc);
        if (!presentResult.has_value()) {
            base::logError("Sandbox", "presentQueue.present failed: {}", presentResult.error().format());
            return FrameOutcome::Failed;
        }

        frameState.slotTimelineValues[slot] = signalValue;
        ++frameState.nextTimelineValue;
        frameState.slot = (slot + 1u) % maxFramesInFlight;

        const gfx::SwapchainStatus presentStatus = presentResult.value();
        if (suboptimalAcquire || presentStatus == gfx::SwapchainStatus::OutOfDate || presentStatus == gfx::SwapchainStatus::Suboptimal) {
            needsRecreate = true;
            return FrameOutcome::NeedsRecreate;
        }

        return FrameOutcome::Presented;
    }

    [[nodiscard]] int runSmokeMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        win::handle::Context context{*contextResult.value()};

        const win::WindowDesc desc{
            .title  = "Arunimesta Smoke",
            .extent = win::WindowExtent{.width = 640u, .height = 360u},
            .flags  = base::Flags<win::WindowFlag>{win::WindowFlag::Resizable}
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create hidden smoke window: {}", windowResult.error().format());
            return 1;
        }

        win::handle::Window window = windowResult.value();
        if (window.isVisible()) {
            base::logError("Sandbox", "Smoke window should start hidden");
            return 1;
        }

        for (uint32_t i = 0u; i < 3u; ++i) {
            context.pollEvents();
        }

        const auto titleResult = window.setTitle("Arunimesta Smoke Updated");
        if (!titleResult.has_value()) {
            base::logError("Sandbox", "Failed to set window title: {}", titleResult.error().format());
            return 1;
        }
        if (window.title() != "Arunimesta Smoke Updated") {
            base::logError("Sandbox", "Unexpected window title after setTitle: '{}'", window.title());
            return 1;
        }

        const win::NativeSurfaceHandle surfaceHandle = window.nativeSurfaceHandle();
        if (!surfaceHandle.isValid()) {
            base::logError("Sandbox", "Native surface handle is invalid");
            return 1;
        }

        auto dynLibResult = win::loadDynLib("kernel32.dll");
        if (!dynLibResult.has_value()) {
            base::logError("Sandbox", "Failed to load kernel32.dll: {}", dynLibResult.error().format());
            return 1;
        }

        win::handle::DynLib kernel32{*dynLibResult.value()};
        const auto          getPidResult = kernel32.symbol<GetCurrentProcessIdFn>("GetCurrentProcessId");
        if (!getPidResult.has_value()) {
            base::logError("Sandbox", "Failed to resolve GetCurrentProcessId: {}", getPidResult.error().format());
            return 1;
        }

        const uint32_t processId = getPidResult.value()();
        if (processId == 0u) {
            base::logError("Sandbox", "GetCurrentProcessId returned 0");
            return 1;
        }

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .applicationName = "Arunimesta Sandbox Smoke"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(surfaceHandle);
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            gfx::handle::Adapter    adapter = adapterResult.value();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicatedVideoMemoryBytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.apiVersion.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = info.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            gfx::handle::Queue graphicsQueue = graphicsQueueResult.value();
            gfx::handle::Queue presentQueue  = presentQueueResult.value();

            gfx::SwapchainDesc swapchainDesc{
                .desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
            if (!swapchainResult.has_value()) {
                base::logError("Sandbox", "Failed to create swapchain: {}", swapchainResult.error().format());
                return 1;
            }
            gfx::handle::Swapchain swapchain = swapchainResult.value();

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Sandbox", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            gfx::handle::TimelineSemaphore frameTimeline = timelineResult.value();

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            const auto startTime       = std::chrono::steady_clock::now();
            bool       needsRecreate   = false;
            uint32_t   framesCompleted = 0u;
            uint32_t   recreateCount   = 0u;

            const auto runFrameBatch = [&](uint32_t targetCount) -> bool {
                uint32_t done    = 0u;
                uint32_t retries = 0u;
                while (done < targetCount) {
                    context.pollEvents();
                    if (needsRecreate) {
                        if (++retries > 4u) {
                            base::logError("Sandbox", "Exceeded swapchain recreate retries in smoke mode");
                            return false;
                        }
                        swapchainDesc.desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
                        if (const auto recResult = swapchain.recreate(swapchainDesc); !recResult.has_value()) {
                            base::logError("Sandbox", "Swapchain recreate failed in smoke mode: {}", recResult.error().format());
                            return false;
                        }
                        ++recreateCount;
                        needsRecreate = false;
                    }

                    const FrameOutcome outcome = renderFrame(swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, computeClearColor(startTime), needsRecreate);
                    if (outcome == FrameOutcome::Failed) {
                        return false;
                    }
                    if (outcome == FrameOutcome::Presented || (outcome == FrameOutcome::NeedsRecreate && needsRecreate)) {
                        // Count a frame once submit+present ran; only retry without incrementing when acquire returned OutOfDate.
                        if (frameState.nextTimelineValue > framesCompleted + 1u) {
                            ++done;
                            ++framesCompleted;
                            retries = 0u;
                        }
                    }
                }
                return true;
            };

            if (!runFrameBatch(5u)) {
                return 1;
            }

            swapchainDesc.desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height};
            if (const auto recResult = swapchain.recreate(swapchainDesc); !recResult.has_value()) {
                base::logError("Sandbox", "Explicit smoke swapchain recreate failed: {}", recResult.error().format());
                return 1;
            }
            ++recreateCount;
            needsRecreate = false;

            if (!runFrameBatch(2u)) {
                return 1;
            }

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed: {}", waitResult.error().format());
                return 1;
            }

            const gfx::BufferDesc vertexBufferDesc{
                .size        = 256u,
                .usage       = gfx::BufferUsageFlag::Vertex | (gfx::BufferUsageFlag::TransferDst | base::Flags<gfx::BufferUsageFlag>{gfx::BufferUsageFlag::DeviceAddress}),
                .memoryUsage = gfx::MemoryUsage::GpuOnly
            };
            const auto bufferResult = device.createBuffer(vertexBufferDesc);
            if (!bufferResult.has_value()) {
                base::logError("Sandbox", "Failed to create smoke GPU buffer: {}", bufferResult.error().format());
                return 1;
            }
            const gfx::BufferHandle vertexBuffer = bufferResult.value();

            std::array<uint32_t, 64> uploadWords{};
            for (size_t i = 0u; i < uploadWords.size(); ++i) {
                uploadWords[i] = static_cast<uint32_t>(i * 3u + 7u);
            }
            if (const auto uploadResult = device.uploadBufferData(vertexBuffer, 0u, std::as_bytes(std::span{uploadWords})); !uploadResult.has_value()) {
                base::logError("Sandbox", "Failed to upload smoke buffer data: {}", uploadResult.error().format());
                return 1;
            }

            const auto infoResult = device.bufferInfo(vertexBuffer);
            if (!infoResult.has_value()) {
                base::logError("Sandbox", "Failed to query smoke buffer info: {}", infoResult.error().format());
                return 1;
            }
            const uint64_t deviceAddress = infoResult.value().deviceAddress;
            if (deviceAddress == 0u) {
                base::logError("Sandbox", "Smoke GPU buffer returned deviceAddress == 0");
                return 1;
            }

            if (!device.destroyBuffer(vertexBuffer)) {
                base::logError("Sandbox", "Failed to destroy smoke GPU buffer");
                return 1;
            }

            const gfx::MemoryStats stats = device.memoryStats();
            if (stats.allocationCount != 0u) {
                base::logError("Sandbox", "Smoke buffer leak detected: allocationCount={}", stats.allocationCount);
                return 1;
            }

            const uint64_t valErrors   = instance.validationErrorCount();
            const uint64_t valWarnings = instance.validationWarningCount();
            if (valErrors > 0u || valWarnings > 0u) {
                base::logError("Sandbox", "Smoke failed with {} Vulkan validation error(s) and {} warning(s)", valErrors, valWarnings);
                return 1;
            }

            base::logInfo(
                "Sandbox",
                "Buffer Phase 4A smoke ok (deviceAddress=0x{:X}, allocationCount={}, blockCount={})",
                deviceAddress,
                stats.allocationCount,
                stats.blockCount
            );

            base::logInfo(
                "Sandbox",
                "Graphics Phase 3B smoke ok (instanceApi={}, deviceApi={}, gfxFamily={}, presentFamily={}, swapchain={}x{}, images={}, frames={}, recreates={}, validationErrors={}, validationWarnings={})",
                instance.apiVersion().format(),
                device.activeApiVersion().format(),
                graphicsQueue.familyIndex(),
                presentQueue.familyIndex(),
                swapchain.extent().width,
                swapchain.extent().height,
                swapchain.imageCount(),
                framesCompleted,
                recreateCount,
                valErrors,
                valWarnings
            );
        }

        window.requestClose();
        if (!window.shouldClose()) {
            base::logError("Sandbox", "Window should report shouldClose() == true after requestClose()");
            return 1;
        }

        const win::WindowExtent windowExtent = window.extent();
        const bool              destroyed    = context.destroyWindow(window.id());
        if (!destroyed || context.windowCount() != 0u) {
            base::logError("Sandbox", "Failed to destroy smoke window cleanly");
            return 1;
        }

        base::logInfo("Sandbox", "Smoke passed (platform={}, extent={}x{}, pid={}, dynlib={})", base::platformName(surfaceHandle.platform), windowExtent.width, windowExtent.height, processId, kernel32.path());
        return 0;
    }

    [[nodiscard]] int runInteractiveMode() {
        namespace base = aru::base;
        namespace win  = aru::windowing;
        namespace gfx  = aru::graphics;

        auto contextResult = win::createContext();
        if (!contextResult.has_value()) {
            base::logError("Sandbox", "Failed to create context: {}", contextResult.error().format());
            return 1;
        }

        win::handle::Context context{*contextResult.value()};

        const base::Flags<win::WindowFlag> windowFlags = win::WindowFlag::Resizable | (win::WindowFlag::Visible | (win::WindowFlag::Centered | base::Flags<win::WindowFlag>{win::WindowFlag::HighDpi}));
        const win::WindowDesc              desc{
            .title  = "Arunimesta Sandbox — Phase 3B",
            .extent = win::WindowExtent{.width = 1280u, .height = 720u},
            .flags  = windowFlags
        };

        auto windowResult = context.createWindow(desc);
        if (!windowResult.has_value()) {
            base::logError("Sandbox", "Failed to create window: {}", windowResult.error().format());
            return 1;
        }

        win::handle::Window window = windowResult.value();
        base::logInfo("Sandbox", "Window opened (id={}, extent={}x{})", window.id(), window.extent().width, window.extent().height);

        int exitCode = 0;

        // Inner scope guarantees graphics objects are destroyed before Window and Context.
        {
            const gfx::InstanceDesc instanceDesc{
                .applicationName = "Arunimesta Sandbox"
            };
            auto instanceResult = gfx::createInstance(instanceDesc);
            if (!instanceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics instance: {}", instanceResult.error().format());
                return 1;
            }

            gfx::handle::Instance instance{*instanceResult.value()};

            auto surfaceResult = instance.createSurface(window.nativeSurfaceHandle());
            if (!surfaceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics surface: {}", surfaceResult.error().format());
                return 1;
            }
            gfx::handle::Surface surface = surfaceResult.value();

            auto adapterResult = instance.selectBestAdapter(gfx::AdapterPreference::HighPerformance, &surface);
            if (!adapterResult.has_value()) {
                base::logError("Sandbox", "Failed to select graphics adapter: {}", adapterResult.error().format());
                return 1;
            }
            gfx::handle::Adapter    adapter = adapterResult.value();
            const gfx::AdapterInfo& info    = adapter.info();
            const uint64_t          vramMb  = info.dedicatedVideoMemoryBytes / (1024ull * 1024ull);

            base::logInfo(
                "Sandbox",
                "GPU selected: '{}' (type={}, api={}, vram={} MB, validation={})",
                info.name,
                gfx::adapterTypeName(info.type),
                info.apiVersion.format(),
                vramMb,
                instance.isValidationActive()
            );

            auto deviceResult = instance.createDevice(gfx::DeviceDesc{.adapterIndex = info.adapterIndex}, &surface);
            if (!deviceResult.has_value()) {
                base::logError("Sandbox", "Failed to create graphics device: {}", deviceResult.error().format());
                return 1;
            }
            gfx::handle::Device device = deviceResult.value();

            auto graphicsQueueResult = device.graphicsQueue();
            if (!graphicsQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire graphics queue: {}", graphicsQueueResult.error().format());
                return 1;
            }
            auto presentQueueResult = device.presentQueue();
            if (!presentQueueResult.has_value()) {
                base::logError("Sandbox", "Failed to acquire present queue: {}", presentQueueResult.error().format());
                return 1;
            }

            gfx::handle::Queue graphicsQueue = graphicsQueueResult.value();
            gfx::handle::Queue presentQueue  = presentQueueResult.value();

            gfx::SwapchainDesc swapchainDesc{
                .desiredExtent = gfx::Extent2D{.width = window.extent().width, .height = window.extent().height}
            };
            auto swapchainResult = device.createSwapchain(surface, swapchainDesc);
            if (!swapchainResult.has_value()) {
                base::logError("Sandbox", "Failed to create swapchain: {}", swapchainResult.error().format());
                return 1;
            }
            gfx::handle::Swapchain swapchain = swapchainResult.value();

            auto timelineResult = device.createTimelineSemaphore(0u);
            if (!timelineResult.has_value()) {
                base::logError("Sandbox", "Failed to create frame timeline semaphore: {}", timelineResult.error().format());
                return 1;
            }
            gfx::handle::TimelineSemaphore frameTimeline = timelineResult.value();

            FrameSyncState frameState{};
            if (!initFrameSyncState(device, frameState)) {
                return 1;
            }

            const auto startTime     = std::chrono::steady_clock::now();
            bool       needsRecreate = false;

            while (!window.shouldClose()) {
                context.pollEvents();
                device.collectDeferredDestructions();

                for (const win::Event& event : context.events()) {
                    switch (event.type) {
                        case win::EventType::WindowResized:
                            base::logInfo("Sandbox", "Event WindowResized: {}x{}", event.width, event.height);
                            needsRecreate = true;
                            break;
                        case win::EventType::WindowMinimized:
                            base::logInfo("Sandbox", "Event WindowMinimized");
                            break;
                        case win::EventType::WindowRestored:
                            base::logInfo("Sandbox", "Event WindowRestored: {}x{}", event.width, event.height);
                            needsRecreate = true;
                            break;
                        case win::EventType::WindowFocused:
                            base::logInfo("Sandbox", "Event WindowFocused");
                            break;
                        case win::EventType::WindowUnfocused:
                            base::logInfo("Sandbox", "Event WindowUnfocused");
                            break;
                        case win::EventType::WindowCloseRequested:
                            base::logInfo("Sandbox", "Event WindowCloseRequested");
                            break;
                        case win::EventType::KeyDown:
                            if (!event.repeated) {
                                base::logInfo("Sandbox", "Event KeyDown: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            }
                            break;
                        case win::EventType::KeyUp:
                            base::logInfo("Sandbox", "Event KeyUp: key={}, modifiers=0x{:X}", static_cast<uint32_t>(event.key), event.modifiers);
                            break;
                        case win::EventType::MouseButtonDown:
                            base::logInfo("Sandbox", "Event MouseButtonDown: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                            break;
                        case win::EventType::MouseButtonUp:
                            base::logInfo("Sandbox", "Event MouseButtonUp: button={}, pos=({}, {})", static_cast<uint32_t>(event.mouseButton), event.mouseX, event.mouseY);
                            break;
                        case win::EventType::MouseScrolled:
                            base::logInfo("Sandbox", "Event MouseScrolled: delta=({}, {})", event.scrollDeltaX, event.scrollDeltaY);
                            break;
                        case win::EventType::None:
                        case win::EventType::MouseMoved:
                        default:
                            break;
                    }
                }

                if (window.input().isKeyPressed(win::KeyCode::Escape)) {
                    base::logInfo("Sandbox", "Escape pressed, closing window");
                    window.requestClose();
                    continue;
                }

                if (window.shouldClose()) {
                    continue;
                }

                const win::WindowExtent currentWinExtent = window.extent();
                if (window.isMinimized() || currentWinExtent.width == 0u || currentWinExtent.height == 0u) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                    continue;
                }

                const gfx::Extent2D currentSwapExtent = swapchain.extent();
                if (needsRecreate || currentWinExtent.width != currentSwapExtent.width || currentWinExtent.height != currentSwapExtent.height) {
                    swapchainDesc.desiredExtent = gfx::Extent2D{.width = currentWinExtent.width, .height = currentWinExtent.height};
                    const auto recreateResult   = swapchain.recreate(swapchainDesc);
                    if (!recreateResult.has_value()) {
                        if (recreateResult.error().code == base::ErrorCode::InvalidArgument) {
                            needsRecreate = true;
                            std::this_thread::sleep_for(std::chrono::milliseconds(16));
                            continue;
                        }
                        base::logError("Sandbox", "Swapchain recreate failed: {}", recreateResult.error().format());
                        exitCode = 1;
                        break;
                    }
                    needsRecreate = false;
                }

                const FrameOutcome outcome = renderFrame(swapchain, graphicsQueue, presentQueue, frameTimeline, frameState, computeClearColor(startTime), needsRecreate);
                if (outcome == FrameOutcome::Failed) {
                    exitCode = 1;
                    break;
                }
            }

            if (const auto waitResult = device.waitIdle(); !waitResult.has_value()) {
                base::logError("Sandbox", "Device waitIdle failed on exit: {}", waitResult.error().format());
                exitCode = 1;
            }

            if (instance.validationErrorCount() > 0u) {
                base::logError("Sandbox", "Exiting with {} Vulkan validation error(s)", instance.validationErrorCount());
                exitCode = 1;
            }
        }

        const bool destroyed = context.destroyWindow(window.id());
        base::logInfo("Sandbox", "Sandbox exiting cleanly (destroyed={}, remainingWindows={})", destroyed, context.windowCount());
        return exitCode;
    }
}

int main(int argc, char* argv[]) {
    bool smokeMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string_view{argv[i]} == "--smoke") {
            smokeMode = true;
            break;
        }
    }

    if (smokeMode) {
        return runSmokeMode();
    }
    return runInteractiveMode();
}
