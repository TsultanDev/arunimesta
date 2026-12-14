# Coding Style

Use the conventions already established in the file or subsystem you are changing. The project is early in development and existing source files do not yet use one completely uniform formatting style; avoid reformatting unrelated code.

## C++ and modules

- Target C++23. CMake also enables C23 for C sources; keep both language standards required and disable compiler extensions as configured at the root.
- Use named modules for the project APIs. Put necessary textual includes in the global module fragment (`module;`) before the module declaration.
- In a module implementation unit, declare the primary module before importing its partitions. Register module interface units in the target's `FILE_SET CXX_MODULES` list.
- Keep module facades focused on re-exporting the intended public partitions.

## Naming and layout

- Use descriptive names that match the surrounding code. Current types use `PascalCase`; functions generally use `camelCase`; private data members use a trailing underscore.
- Follow the indentation and brace layout of the file being edited. Existing files include both tabs and spaces, so prefer a consistent local style over broad formatting changes.
- Keep includes/imports near the start of the translation unit and group standard-library, third-party, and project dependencies clearly.

## Ownership and errors

- Give SDL and Vulkan resources one clear owner and release them through RAII, typically in the owning object's destructor. Destroy dependent Vulkan objects (such as a debug messenger) before their parent instance.
- Make owning resource wrappers non-copyable when copying would duplicate ownership; provide move operations when ownership transfer is needed.
- Use `std::expected` and `std::unexpected` for recoverable operation failures at APIs that already follow that pattern. Keep error codes explicit and handle failures at call sites.

## CMake

- Keep target-specific sources, module file sets, compile features, and link dependencies in the corresponding subdirectory `CMakeLists.txt`.
- Reuse the root `arunimesta_compiler_options` interface target for project compiler options rather than duplicating common flags.
- Keep preset names and documentation aligned with `CMakePresets.json` and the vcpkg manifest.
