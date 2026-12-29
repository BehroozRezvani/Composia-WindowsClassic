# Composia Windows Classic

A Windows 2000-style theme for
[Composia](https://github.com/BehroozRezvani/Composia). It uses Tahoma,
beveled edges, dotted focus cues and segmented progress bars. Windows
continues to draw the outer window frame.

## Installation

In an existing Composia app, add this after `add_executable`. Replace
`my_app` with your target name.

```cmake
include(FetchContent)

FetchContent_Declare(ComposiaWindowsClassic
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WindowsClassic.git
    GIT_TAG v0.1.2)
FetchContent_MakeAvailable(ComposiaWindowsClassic)

target_link_libraries(my_app PRIVATE Composia::WindowsClassic)
```

The theme requires Composia 0.4. CMake reuses your `Composia::Controls` target
or installed SDK and fetches a tested revision if neither is available.
If you use a prebuilt theme, rebuild it when you change the Composia SDK.

<details>
<summary>Starting a new app</summary>

Use [Composia's Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
Save the [usage example](#usage) as `main.cpp` and put these files beside it.

`vcpkg.json`

```json
{ "dependencies": ["wil", "cppwinrt"] }
```

`CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_app LANGUAGES CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(ComposiaWindowsClassic
    GIT_REPOSITORY https://github.com/BehroozRezvani/Composia-WindowsClassic.git
    GIT_TAG v0.1.2)
FetchContent_MakeAvailable(ComposiaWindowsClassic)

add_executable(my_app WIN32 main.cpp ${COMPOSIA_MANIFEST})
target_link_libraries(my_app PRIVATE Composia::WindowsClassic)
```

From an x64 Visual Studio developer PowerShell with `VCPKG_ROOT` set to your
vcpkg checkout, run

```powershell
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build
./build/my_app.exe
```

</details>

[Install with vcpkg](ports/README.md)

## Usage

Apply the theme to the window first, then set individual control styles.
Keep the connection alive to follow Windows appearance changes.

```cpp
#include <composia/Application.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/WindowsClassic.hpp>
#include <memory>

namespace look = composia::windowsclassic;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int show) {
    using namespace composia;
    Application app;
    auto sync = std::make_shared<controls::Toggle>(L"Automatic sync");
    auto panel = std::make_shared<Element>(ElementLayout{
        .kind = ElementLayout::Kind::stack, .padding = layout::Insets::all(20)});
    panel->add(sync);
    ElementWindow window(app, L"Settings", 320, 160, panel);

    auto style = [&](const Appearance& appearance) {
        look::Theme theme{appearance};
        theme.apply(window);
        theme.apply(*sync, look::ToggleStyle::toggleSwitch);
    };
    style(app.appearance());
    auto follow = app.on_appearance_changed(style);
    window.show(show);
    return app.run();
}
```

Use `theme.apply_tree(*panel)` for a subtree. Style controls added later,
context menus and suggestion controllers directly with `theme.apply`.

The default light palette follows Windows Standard. Dark mode uses a
custom dark palette with the same relief. Pass a
[color scheme](include/composia/WindowsClassic.hpp) as the second argument
to `Theme` to override the colors. Windows high contrast takes priority.

Use `theme.apply(*ok, look::ButtonStyle::defaultButton)` to draw a default
button. Your application handles Enter. Pass a row height of 17 DIPs when
constructing a dropdown for compact menus. Scale custom list row heights
with the Windows text size.

For compact dialog sizing, call `button.set_preferred_size({});` to let the
theme measure the label. Checkboxes and unselected dropdowns also measure their labels.

Progress bars request at least 12 DIPs of height and rings request 32 DIPs.
For a smaller indicator, call `progress.set_label_measure({})` after
`theme.apply(progress)` and set the preferred size. Dark mode uses the
palette's `hotlight` color for active progress. Switches and rings are
Classic-style additions.

Leave 12 DIPs at the trailing edge of scrolling content for the scrollbar.
Lists reserve that space automatically.

Context menus measure labels and shortcuts when opened. With an SDK
that predates `ContextMenu::set_measure`, size menus in the app.

For focus cues above opaque content, use a Composia SDK with
`ScrollView::set_overlay_renderer` and a second renderer in
`List::set_row_renderer`. With older SDKs, leave a 1 DIP transparent margin
around row content and around the viewport when no scrollbar is visible.

Use a detached dropdown for system slide effects. It opens 4 DIPs from the
field with a flat border, thin scrollbars and single-line separators.
In-window popups, context menus and suggestions open immediately. Context
menus and suggestions keep the system window corners. Hovering a popup row
outlines it. Enter still uses the selected row.

## Gallery

Use [Composia’s Windows toolchain](https://github.com/BehroozRezvani/Composia#requirements).
From this directory in an x64 Visual Studio developer PowerShell with
`VCPKG_ROOT` set, run

```powershell
cmake -S . -B out/build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build out/build
ctest --test-dir out/build --output-on-failure
./out/build/windowsclassic-gallery.exe
```

The [gallery](gallery/main.cpp) previews a desktop and sample window.
Change the background, color scheme or progress indicator. Apply and
Revert affect the preview only. No system settings are changed.

Run the optional `COMPOSIA_WINDOWSCLASSIC_DESKTOP_TESTS` on an isolated desktop.

[MIT License](LICENSE)
