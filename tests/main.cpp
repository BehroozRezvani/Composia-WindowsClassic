#include <composia/WindowsClassic.hpp>
#include "../src/Motion.hpp"
#include <composia/Application.hpp>
#include <composia/ElementAccessibility.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/TextBox.hpp>
#include <composia/Picker.hpp>
#include <composia/Progress.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Panel.hpp>
#include <composia/Text.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string_view>
#include <vector>

using namespace composia;
namespace ui = composia::controls;
using windowsclassic::Theme;

namespace {
void require(bool condition, const char* message) {
    if (!condition) { throw std::runtime_error(message); }
}

// Read a patch of device pixels starting at a DIP position on the Composition atlas.
std::vector<std::uint32_t> pixels(Application& app, ElementTree& tree, float x, float y,
                                  UINT width, UINT height, UINT dpi = 96) {
    using namespace winrt::Windows::Graphics::DirectX;
    const auto& graphics = app.graphics();
    auto surface = graphics.composition_device().CreateDrawingSurface({512, 512},
        DirectXPixelFormat::B8G8R8A8UIntNormalized, DirectXAlphaMode::Premultiplied);
    tree.update_layout();
    ScopedSurfaceDraw draw{surface, graphics, dpi};
    tree.paint(draw);
    auto* dc = draw.context().get();
    wil::com_ptr<ID2D1Bitmap1> copy;
    const auto properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        dc->GetPixelFormat());
    THROW_IF_FAILED(dc->CreateBitmap({width, height}, nullptr, 0, properties, copy.put()));
    const auto offset = draw.update_offset();
    const UINT32 left = offset.x + static_cast<UINT32>(x * dpi / 96);
    const UINT32 top = offset.y + static_cast<UINT32>(y * dpi / 96);
    const D2D1_RECT_U source{left, top, left + width, top + height};
    // CopyFromRenderTarget requires an empty clip stack. Restore the surface clip before finish.
    dc->PopAxisAlignedClip();
    const HRESULT copied = copy->CopyFromRenderTarget(nullptr, dc, &source);
    dc->PushAxisAlignedClip(draw.update_bounds(), D2D1_ANTIALIAS_MODE_ALIASED);
    THROW_IF_FAILED(copied);
    draw.finish();
    std::vector<std::uint32_t> result(width * height);
    D2D1_MAPPED_RECT data;
    THROW_IF_FAILED(copy->Map(D2D1_MAP_OPTIONS_READ, &data));
    for (UINT row = 0; row < height; ++row) {
        for (UINT col = 0; col < width; ++col) {
            const auto* b = data.bits + row * data.pitch + 4 * col;
            result[row * width + col] = (b[2] << 16) | (b[1] << 8) | b[0];
        }
    }
    THROW_IF_FAILED(copy->Unmap());
    return result;
}

std::uint32_t pixel(Application& app, ElementTree& tree, float x, float y, UINT dpi = 96) {
    return pixels(app, tree, x, y, 1, 1, dpi).front();
}

void motion() {
    using namespace windowsclassic::detail;
    using namespace std::chrono_literals;
    require(!Theme{Appearance{.animations = false}}.animations(), "Ignored the system motion preference");
    require(!Theme{Appearance{.highContrast = true}}.animations(), "Contrast enabled motion");
    constexpr PopupEffects off{false, true, true, true};
    constexpr PopupEffects comboOnly{true, true, false, true};
    constexpr PopupEffects menuOnly{true, false, true, false};
    constexpr PopupEffects fade{true, true, true, true};
    require(off.choose(false) == PopupEffect::none && off.choose(true) == PopupEffect::none, "UI effects disabled");
    require(comboOnly.choose(false) == PopupEffect::slide && comboOnly.choose(true) == PopupEffect::none,
            "Menu master switch did not override fade");
    require(menuOnly.choose(false) == PopupEffect::none && menuOnly.choose(true) == PopupEffect::slide,
            "Menu and combo preferences crossed");
    require(fade.choose(false) == PopupEffect::slide && fade.choose(true) == PopupEffect::fade,
            "Only menus should fade");
    require(slide_origin(72, 100, 80) == -72 && slide_origin(72, -60, 40) == 72 && popupDuration == 200ms,
            "A popup should slide away from its trigger");
    require(marquee_frame(29ms, marqueeInterval).step == 0 && marquee_frame(30ms, marqueeInterval).step == 1 &&
            marquee_frame(94ms, marqueeInterval).step == 3 && marquee_frame(94ms, marqueeInterval).delay == 26 &&
            marquee_frame(89ms, ringInterval).step == 0 && marquee_frame(90ms, ringInterval).step == 1,
            "Marquee and ring must keep independent intervals");
}

// Pump the desktop dispatcher until a renderer damages the tree. A missing tick
// fails on the deadline, independent of the machine's frame rate.
void next_frame(ElementTree& tree) {
    const auto deadline = GetTickCount64() + 3000;
    while (!tree.take_dirty_bounds()) {
        require(GetTickCount64() < deadline, "An animation did not request another frame");
        MsgWaitForMultipleObjectsEx(0, nullptr, 30, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
}

void motion_lifetime() {
    using windowsclassic::detail::Motion;
    auto target = std::make_shared<Element>();
    ElementTree tree(target);
    tree.set_viewport({50, 50});
    (void)tree.take_dirty_bounds();
    bool stale{};
    for (int i = 0; i < 100; ++i) {
        Motion abandoned{true};
        abandoned.request([&] { stale = true; }, 1);
    }
    Motion reduced{false};
    reduced.request([&] { stale = true; }, 1);
    Motion live{true};
    int paints{};
    live.request([&] { stale = true; }, 500);
    live.request([&] { ++paints; target->invalidate(); }, 16);
    next_frame(tree);
    require(!stale && paints == 1, "A cancelled or superseded repaint ran");
}

void buttons(Application& app) {
    using namespace windowsclassic;
    for (bool dark : {false, true}) {
        const Theme theme{Appearance{.dark = dark, .animations = false}};
        const auto colors = theme.colors();
        if (!dark) {
            require(colors.background == 0xd4d0c8 && colors.highlight == 0x0a246a && colors.window == 0xffffff,
                    "Windows Classic system colors");
        }
        auto button = std::make_shared<ui::Button>(L"OK", [] {});
        ElementTree tree(button);
        tree.set_viewport({150, 26});
        tree.set_background(colors.background);
        theme.apply(*button);
        require(pixel(app, tree, 8, 13, 144) == colors.background && button->desired_size().height >= 23 &&
                button->desired_size().width >= 75, "Classic button metrics or face at 150% DPI");
        const auto across = pixels(app, tree, 0, 13, 150, 1);
        require(across[0] == colors.highlight3d && across[1] == colors.background &&
                across[148] == colors.shadow && across[149] == colors.darkShadow, "Raised bevel");
        tree.pointer({PointerEvent::Kind::move, {50, 13}});
        require(pixels(app, tree, 0, 13, 150, 1) == across, "A standard button changed on hover");
        tree.pointer({PointerEvent::Kind::down, {50, 13}, PointerEvent::Button::left});
        require(pixel(app, tree, 0, 13) == colors.shadow && pixel(app, tree, 149, 13) == colors.shadow,
                "Pressed button kept its raised edge");
        tree.pointer({PointerEvent::Kind::up, {50, 13}, PointerEvent::Button::left});
        tree.pointer_leave();
        theme.apply(*button, ButtonStyle::defaultButton);
        require(pixel(app, tree, 0, 13) == colors.foreground, "Default button lost its outer frame");
        theme.apply(*button, ButtonStyle::flat);
        const auto idle = pixel(app, tree, 0, 13);
        tree.pointer({PointerEvent::Kind::move, {50, 13}});
        require(pixel(app, tree, 0, 13) != idle, "Flat button did not rise on hover");
        tree.pointer_leave();
        theme.apply(*button, ButtonStyle::link);
        require(pixel(app, tree, 75, 19) != colors.background, "Missing link underline");
        theme.apply(*button);
        const auto label = pixels(app, tree, 50, 4, 50, 18);
        button->set_enabled(false);
        require(pixels(app, tree, 50, 4, 50, 18) != label, "Disabled text still appears active");
    }
    auto palette = ColorScheme::light();
    palette.background = 0x86a6be;
    auto button = std::make_shared<ui::Button>(L"Save", [] {});
    ElementTree tree(button);
    tree.set_viewport({150, 26});
    Theme{Appearance{}, palette}.apply(*button);
    require(pixel(app, tree, 9, 13) == palette.background, "Custom palette did not outlive Theme");
    const Appearance contrast{.highContrast = true, .colors = {.window = 0x010203, .windowText = 0xffffff,
        .buttonFace = 0x152030, .buttonText = 0xffffff, .highlight = 0x008080, .highlightText = 0xffffff}};
    Theme{contrast, palette}.apply(*button);
    require(pixel(app, tree, 12, 13) == contrast.colors.buttonFace, "Contrast colors lost to custom colors");

    // Red alone is a poor guide to the direction of the disabled relief.
    button->set_enabled(false);
    auto picker = std::make_shared<ui::Dropdown>(L"Open", ui::Items::strings({L"One"}));
    picker->set_enabled(false);
    ElementTree field(picker);
    field.set_viewport({120, 26});
    for (bool light : {true, false}) {
        palette.background = light ? 0x40a0a0 : 0x992020;
        const Theme custom{Appearance{}, palette};
        custom.apply(*button);
        custom.apply(*picker);
        const auto label = pixels(app, tree, 48, 4, 54, 18);
        const auto shadow = light ? palette.highlight3d : palette.darkShadow;
        require(pixel(app, field, 110, 15) == shadow, "Disabled arrow ignored the face brightness");
        require((*std::max_element(label.begin(), label.end()) > 0xaaaaaa) == light,
                "Disabled caption ignored the face brightness");
    }
}

void keyboard_focus(Application& app) {
    const Theme theme{Appearance{.highContrast = true, .colors = {.window = 0, .windowText = 0xffffff,
        .buttonFace = 0xffffff, .buttonText = 0, .highlight = 0x003399, .highlightText = 0xffffff}}};
    const auto check = [&](const auto& control) {
        ElementWindow window(app, L"Focus", 200, 90, control);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 40});
        const auto idle = pixels(app, tree, 0, 0, 140, 9);
        tree.focus(control.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
        require(control->focus_visible() && pixels(app, tree, 0, 0, 140, 9) != idle,
                "High contrast focus is invisible");
        if constexpr (requires { control->set_overlay_renderer({}); }) {
            if (control->scroll_limit() == 0) { return; }
            control->set_scrollbar(false);
            require(pixels(app, tree, 0, 0, 140, 9) != idle, "Hiding the scrollbar hid the focus ring");
            control->set_scrollbar(true);
            tree.set_viewport({180, 400});
            require(pixels(app, tree, 0, 0, 140, 9) != idle && control->scroll_limit() == 0,
                    "The focus ring disappeared when the content fit");
            tree.focus(nullptr);
            require(pixels(app, tree, 0, 0, 140, 9) == idle, "The scroll view kept its focus ring after losing focus");
            if constexpr (requires { control->current(); }) {
                tree.focus(control.get());
                (void)pixels(app, tree, 0, 0, 140, 9);
                (void)tree.take_dirty_bounds();
                tree.key({VK_DOWN, true});
                (void)pixels(app, tree, 0, 0, 140, 9);
                const auto damage = tree.take_dirty_bounds();
                require(control->current() && damage && damage->height >= control->bounds().height,
                        "Navigating to a row left part of the viewport outline behind");
            }
        }
    };
    auto button = std::make_shared<ui::Button>(L"Print", [] {});
    ElementWindow window(app, L"Print", 200, 90, button);
    const Theme normal{Appearance{.animations = false}};
    normal.apply(window);
    auto& tree = window.elements();
    tree.set_viewport({180, 30});
    tree.focus(button.get());
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
    const auto row = pixels(app, tree, 8, 4, 4, 1);
    require(row[0] == normal.colors().foreground && row[1] == normal.colors().background &&
            row[0] == row[2] && row[1] == row[3], "The focus cue should be dotted");
    check(std::make_shared<ui::List>(L"Empty", ui::Items::strings({})));
    check(std::make_shared<ui::Button>(L"Save", [] {}));
    check(std::make_shared<ui::Dropdown>(L"Choose", ui::Items::strings({L"Blue"})));
    check(std::make_shared<ui::Menu>(L"Edit", ui::Items::strings({L"Copy"})));
    auto view = std::make_shared<ui::ScrollView>(L"Document");
    auto page = std::make_shared<Panel>([](ScopedSurfaceDraw& draw, layout::Size size) {
        draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(0x808080));
    });
    page->set_preferred_size({180, 200});
    view->set_content(page);
    check(view);

    auto cards = ui::Items::strings({L"One", L"Two", L"Three"});
    cards.content = [](std::size_t) {
        return std::make_shared<Panel>([](ScopedSurfaceDraw& draw, layout::Size size) {
            draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(0x404040));
        });
    };
    [&](const auto& list) {
        if constexpr (requires { list->set_overlay_renderer({}); }) { check(list); }
    }(std::make_shared<ui::List>(L"Cards", cards, 40, 40));
}

void choices(Application& app) {
    using Kind = PointerEvent::Kind;
    const Theme theme{Appearance{.animations = false}};
    const auto colors = theme.colors();
    auto box = std::make_shared<ui::Toggle>(L"Notifications");
    ElementTree tree(box);
    tree.set_viewport({200, 32});
    tree.set_background(colors.background);
    theme.apply(*box);
    const auto unchecked = pixels(app, tree, 2, 8, 15, 16);
    tree.focus(box.get());
    tree.key({VK_SPACE, true});
    tree.key({VK_SPACE, false});
    require(box->checked() && pixels(app, tree, 2, 8, 15, 16) != unchecked, "Keyboard checkbox selection");
    const Theme darkSwitch{Appearance{.dark = true}};
    darkSwitch.apply(*box, windowsclassic::ToggleStyle::toggleSwitch);
    require(pixel(app, tree, 7, 16) == darkSwitch.colors().hotlight, "Dark switch lost its active track");
    Theme{Appearance{.animations = true}}.apply(*box, windowsclassic::ToggleStyle::toggleSwitch);
    require(pixel(app, tree, 7, 16) == colors.highlight && pixel(app, tree, 22, 16) == colors.background,
            "Switch track or thumb");
    constexpr float on = 22, off = 7;
    const auto send = [&](Kind kind, float x) {
        tree.pointer({kind, {x, 16}, PointerEvent::Button::left});
    };
    int changes{};
    auto changed = box->on_change([&](bool) { ++changes; });
    send(Kind::down, on);
    send(Kind::move, off);
    require(box->drag_position() == 0 && box->accessibility()->toggle->on && changes == 0 &&
            pixel(app, tree, off, 16) == colors.background, "Switch drag preview or committed value");
    tree.key({VK_ESCAPE, true});
    send(Kind::up, off);
    require(box->checked() && !box->drag_position() && changes == 0 &&
            pixel(app, tree, off, 16) == colors.highlight, "Escape did not snap back");
    tree.key({VK_SPACE, true});
    tree.key({VK_SPACE, false});
    require(!box->checked() && pixel(app, tree, on, 16) == colors.window, "Keyboard switch should snap immediately");
    box->set_checked(true);
    changes = 0;
    send(Kind::down, on);
    send(Kind::move, off);
    send(Kind::up, off);
    require(!box->checked() && changes == 1 && pixel(app, tree, on, 16) == colors.window,
            "Switch release did not commit once");
    tree.pointer_leave();
    const auto enabled = pixels(app, tree, 0, 4, 30, 24);
    box->set_enabled(false);
    require(pixels(app, tree, 0, 4, 30, 24) != enabled, "Disabled switch looks enabled");
    box->set_enabled(true);
    theme.apply(*box);
    send(Kind::down, off);
    send(Kind::move, on);
    require(!box->drag_position(), "Checkbox kept the switch gesture");
    send(Kind::up, on);

    auto group = std::make_shared<ui::RadioGroup>(L"Sort", std::vector<std::wstring>{L"Date", L"Size"});
    theme.apply(*group);
    ElementTree radios(group);
    radios.set_viewport({180, 80});
    radios.update_layout();
    radios.focus(group.get());
    radios.key({VK_DOWN, true});
    const auto r = group->option(1).viewport_bounds();
    require(group->selected() == 1 && pixel(app, radios, 6, r.y + r.height / 2) == colors.foreground,
            "Keyboard radio selection");
}

void ranges(Application& app) {
    const Theme theme{Appearance{.dark = true, .animations = false}};
    const auto colors = theme.colors();
    for (auto axis : {layout::Axis::horizontal, layout::Axis::vertical}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto slider = std::make_shared<ui::Slider>(L"Gain", -50, 50, 25, 1, 10, axis);
        theme.apply(*slider);
        ElementTree tree(slider);
        tree.set_background(colors.background);
        tree.set_viewport(vertical ? layout::Size{40, 200} : layout::Size{200, 40});
        auto sample = [&](float along, float across) {
            return pixel(app, tree, vertical ? across : along, vertical ? along : across);
        };
        const float pos = vertical ? 50.f : 150.f;
        require(sample(pos, 19) == colors.background && sample(100, 19) == colors.darkShadow, "Slider thumb or slot");
        require(sample(pos - 5, 18) == colors.highlight3d && sample(pos + 5, 18) == colors.darkShadow,
                "Missing raised grip");
        slider->set_value(vertical ? 50 : -50);
        require(sample(7, 19) == colors.background && sample(pos, 19) == colors.darkShadow,
                "Clipped endpoint or stale thumb");

        auto splitter = std::make_shared<ui::Splitter>(L"Divider", 0, 200, 100, axis);
        theme.apply(*splitter);
        ElementTree panes(splitter);
        panes.set_background(colors.window);
        panes.set_viewport(vertical ? layout::Size{200, 9} : layout::Size{9, 200});
        const auto grip = pixels(app, panes, 0, 0, 9, 9);
        require(grip[0] == colors.background && grip[40] != grip[0], "Raised divider");
        panes.pointer({PointerEvent::Kind::down, {4, 4}, PointerEvent::Button::left});
        require(pixels(app, panes, 0, 0, 9, 9) != grip, "The divider did not react to a press");
        panes.pointer({PointerEvent::Kind::up, {4, 4}, PointerEvent::Button::left});
    }
}

void progress(Application& app) {
    auto stack = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    auto measured = std::make_shared<ui::Progress>(L"Copy", 0, 100, 50);
    stack->add(measured);
    ElementTree stackTree(stack);
    stackTree.set_viewport({96, 64});
    const Theme classic{Appearance{.animations = false}};
    classic.apply_tree(*stack);
    stackTree.update_layout();
    require(measured->bounds().height == 12 && pixel(app, stackTree, 3, 6) == classic.colors().highlight,
            "The default progress bar has no room for its blocks");
    measured->set_value(std::nullopt);
    require(pixel(app, stackTree, 48, 6) == classic.colors().highlight, "The default busy bar is empty");
    classic.apply(*measured, windowsclassic::ProgressStyle::ring);
    stackTree.update_layout();
    require(measured->bounds().height == 32 && pixel(app, stackTree, 48, 2) == classic.colors().highlight,
            "The default ring is clipped");
    measured->set_preferred_size({100, 20});
    classic.apply(*measured);
    stackTree.update_layout();
    require(measured->bounds().height == 20, "Restyling ignored a taller bar");

    auto bar = std::make_shared<ui::Progress>(L"Copy", 20, 80, 50);
    ElementTree tree(bar);
    tree.set_viewport({100, 12});
    const Theme look{Appearance{.animations = false}};
    const auto ink = look.colors().highlight;
    look.apply(*bar);
    const auto line = pixels(app, tree, 0, 6, 100, 1);
    require(line[0] == look.colors().shadow && line[3] == ink && line[8] == look.colors().background &&
            line[11] == ink && line[80] != ink && line[99] == look.colors().highlight3d,
            "Segmented progress, gaps or recessed edge");
    tree.set_background(0xabcdef);
    for (auto size : {layout::Size{100, 0}, layout::Size{0, 12}}) {
        tree.set_viewport(size);
        require(pixel(app, tree, 1, 2) == 0xabcdef, "An empty progress viewport painted outside its bounds");
    }
    tree.set_viewport({100, 4});
    require(pixel(app, tree, 1, 2) == ink, "A constrained bar lost its value");
    tree.set_viewport({40, 40});
    look.apply(*bar, windowsclassic::ProgressStyle::ring);
    require(pixel(app, tree, 37, 20) == ink && pixel(app, tree, 2, 20) != ink, "Ring range or direction");
    bar->set_value(std::nullopt);
    require(pixel(app, tree, 20, 2) == ink, "Stationary busy cue");
    for (auto style : {windowsclassic::ProgressStyle::bar, windowsclassic::ProgressStyle::ring}) {
        Theme{Appearance{}}.apply(*bar, style);
        (void)tree.take_dirty_bounds();
        pixel(app, tree, 20, 2);
        next_frame(tree);
    }
    bar->set_value(20);
    require(pixel(app, tree, 20, 2) != ink, "Busy motion ran into an empty ring");

    const Theme dark{Appearance{.dark = true, .animations = false}};
    bar->set_value(50);
    dark.apply(*bar);
    tree.set_viewport({100, 12});
    require(pixel(app, tree, 3, 6) == dark.colors().hotlight, "Dark progress blocks need a light fill");
    tree.set_viewport({40, 40});
    dark.apply(*bar, windowsclassic::ProgressStyle::ring);
    require(pixel(app, tree, 37, 20) == dark.colors().hotlight, "Dark ring needs a light fill");
    const Theme contrast{Appearance{.dark = true, .highContrast = true,
        .colors = {.highlight = 0x12ab34, .hotlight = 0xff00ff}}};
    contrast.apply(*bar);
    tree.set_viewport({100, 12});
    require(pixel(app, tree, 3, 6) == contrast.colors().highlight, "Contrast progress lost its system color");
}

void disabled_rich_text(Application& app) {
    [&]<class Options>(Options options) {
        if constexpr (requires { options.richText; }) {
            options.richText = true;
            auto box = std::make_shared<TextBox>(options);
            box->set_rtf(R"({\rtf1\ansi{\colortbl;\red255\green0\blue0;}\cf1\fs36\b WWW})");
            Theme{Appearance{.dark = true}}.apply(*box);
            ElementTree tree(box);
            tree.set_viewport({220, 72});
            const auto ink = [&] {
                const auto patch = pixels(app, tree, 6, 6, 180, 60);
                return *std::max_element(patch.begin(), patch.end());
            };
            const auto enabled = ink();
            box->set_enabled(false);
            const auto dim = ink();
            require((dim >> 16) > (dim & 255) + 30 && (dim >> 16) < (enabled >> 16),
                    "Disabling rich text should dim the red text without recoloring it");
            Theme{Appearance{.highContrast = true, .colors = {.grayText = 0x00ff00}}}.apply(*box);
            const auto contrast = ink();
            require((contrast >> 16) > 220 && (contrast & 255) < 60, "High contrast hid the rich text");
        }
    }(TextBox::Options{});
}

void editing(Application& app) {
    TextBox::Options options{.name = L"Name", .maxLength = 16, .placeholder = L"Type a name"};
    auto box = std::make_shared<TextBox>(options, L"London");
    box->select(1, 3);
    const Theme theme{Appearance{.dark = true}};
    const auto colors = theme.colors();
    theme.apply(*box);
    require(box->text() == L"London" && box->selection().start == 1 && box->selection().end == 3 &&
            box->options().maxLength == 16, "Styling replaced the editor state");
    ElementTree tree(box);
    tree.set_viewport({200, 72});
    tree.set_background(colors.background);
    const auto edge = pixels(app, tree, 0, 60, 200, 1);
    require(edge[0] == colors.shadow && edge[1] == colors.darkShadow && edge[120] == colors.window &&
            edge[198] == colors.background && edge[199] == colors.highlight3d, "Sunken text box frame");
    tree.focus(box.get());
    require(pixel(app, tree, 1, 60) == colors.darkShadow, "Focus changed the classic frame");
    box->set_enabled(false);
    require(pixel(app, tree, 100, 60) == colors.background, "Disabled field kept an editable face");
    box->set_text(L"");
    require(box->options().placeholder == options.placeholder && box->text().empty(), "Hint became a value");
}

void scrollbars(Application& app) {
    const Theme theme{Appearance{}};
    const auto colors = theme.colors();
    for (auto axis : {layout::Axis::vertical, layout::Axis::horizontal}) {
        const bool vertical = axis == layout::Axis::vertical;
        auto view = std::make_shared<ui::ScrollView>(L"Files", axis, 100);
        auto content = std::make_shared<Element>();
        content->set_preferred_size({400, 400});
        view->set_content(content);
        theme.apply(*view);
        ElementTree tree(view);
        tree.set_background(colors.window);
        tree.set_viewport({100, 100});
        auto sample = [&](float along, float across) {
            return pixel(app, tree, vertical ? across : along, vertical ? along : across);
        };
        require(sample(10, 94) == colors.background && sample(80, 94) == colors.light3d,
                "Classic scrollbar should remain visible at rest");
        view->set_scroll_offset(view->scroll_limit());
        require(sample(10, 94) == colors.light3d && sample(85, 94) == colors.background,
                "Thumb did not follow the scroll offset");
        view->set_scrollbar(false);
        require(sample(10, 94) == colors.window && sample(85, 94) == colors.window,
                "Hidden scrollbar retained its track or thumb");
    }
}

void popup_row_focus(Application& app, const Theme& theme, const ui::Items& items) {
    auto field = std::make_shared<ui::Dropdown>(L"City", items);
    field->set_selected(0);
    auto stack = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    stack->add(field);
    ElementWindow window(app, L"Popup", 180, 230, std::make_shared<ui::PopupHost>(stack));
    theme.apply(*field);
    auto& tree = window.elements();
    tree.set_viewport({180, 230});
    tree.update_layout();
    tree.focus(field.get());
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_SHIFT, 0);
    require(field->open(), "Dropdown did not open");
    const auto& popup = field->popup();
    auto check = [&](std::size_t current) {
        tree.update_layout();
        require(popup.current() == current, "Wrong current row");
        const auto b = popup.viewport_bounds();
        for (UINT dpi : {96u, 192u}) {
            for (std::size_t i : {0u, 1u}) {
                const auto y = b.y + popup.row_bounds(i).y;
                const auto edge = pixel(app, tree, b.x + 71, y, dpi);
                require(edge == (i == current ? 0x003399u : i ? 0xffffffu : 0x404040u),
                        "The popup focus cue did not follow the current row over opaque content");
            }
        }
    };
    check(0);
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
    check(1);
    SendMessageW(window.hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
    require(!field->expanded() && field->selected() == 0, "Escape committed the preview");
}

void dropdown_size(Application&) {
    auto measure = [](const wchar_t* name, float scale) {
        auto field = std::make_shared<ui::Dropdown>(name, ui::Items::strings({L"Small"}));
        field->set_selected(0);
        field->set_preferred_size({120, 32});
        Theme{Appearance{.textScale = scale}}.apply(*field);
        ElementTree tree(field);
        tree.set_viewport({800, 200});
        tree.update_layout();
        const auto selected = field->desired_size();
        if (*name) {
            field->set_selected({});
            tree.update_layout();
            require(field->desired_size().width > selected.width, "Clearing the selection clipped the placeholder");
            field->set_selected(0);
            tree.update_layout();
            require(field->desired_size().width == selected.width, "The hidden placeholder kept its width");
            field->set_items(ui::Items::strings({L"Large"}));
            tree.update_layout();
            require(field->desired_size().width > selected.width, "Replacing items clipped the placeholder");
        }
        return selected;
    };
    constexpr auto name = L"Choose the document typography";
    const auto normal = measure(name, 1);
    const auto large = measure(L"", 2.25f);
    require(large.width > normal.width, "The minimum dropdown width ignored text scaling");
    require(normal.width == 120 && large.width == measure(name, 2.25f).width,
            "An accessible name widened the selected field");
    require(large.height > normal.height && large.height >= 36,
            "A dropdown without a name clipped its scaled selection");
}

void row_focus(Application& app) {
    const Theme theme{Appearance{.highContrast = true, .colors = {.window = 0, .windowText = 0xffffff,
        .buttonFace = 0, .buttonText = 0xffffff, .highlight = 0x003399, .highlightText = 0xffffff}}};
    auto items = ui::Items::strings({L"London", L"Paris"});
    items.content = [](std::size_t i) {
        // The second row matches the color of the focus dots.
        return std::make_shared<Panel>([i](ScopedSurfaceDraw& draw, layout::Size size) {
            draw.context()->FillRectangle({0, 0, size.width, size.height}, draw.solid_brush(i ? 0xffffff : 0x404040));
        });
    };
    [&](const auto& list) {
        ElementWindow window(app, L"Rows", 200, 100, list);
        theme.apply(window);
        auto& tree = window.elements();
        tree.set_viewport({180, 96});
        tree.focus(list.get());
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(list->focus_visible() && list->current() == 0, "The first row did not become current");
        if constexpr (requires { list->set_row_renderer({}, {}); }) {
            require(pixel(app, tree, 70, 0) == 0xffffff && pixel(app, tree, 70, 20) == 0x404040,
                    "Opaque content covered the current row's focus ring");
            SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
            require(list->current() == 1 && pixel(app, tree, 70, 0) == 0x404040 &&
                    pixel(app, tree, 70, 40) == 0xffffff, "The focus ring did not follow the current row");
            require(pixel(app, tree, 71, 40) == 0x003399 && pixel(app, tree, 71, 60) == 0xffffff,
                    "White content hid the white focus dots");
            list->replace_items(items, std::nullopt, 1);
            require(!list->selected() && list->current() == 1 && pixel(app, tree, 70, 40) == 0xffffff &&
                    pixel(app, tree, 71, 40) == 0, "Focus on an unselected row used the selection colors");
            popup_row_focus(app, theme, items);
            list->set_row_renderer({});
            require(pixel(app, tree, 71, 40) == 0xffffff, "Replacing the row renderer kept the theme's focus ring");
            theme.apply(*list);
        }
        list->set_items(ui::Items::strings({L"London"}));
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_HOME, 0);
        require(pixel(app, tree, 70, 0) == 0xffffff, "A row without content lost its focus ring");
    }(std::make_shared<ui::List>(L"Cities", items, 40, 96));
}

void rows(Application& app) {
    const Theme theme{Appearance{.animations = false}};
    auto list = std::make_shared<ui::List>(L"Cities",
        ui::Items{10000, [](std::size_t i) { return std::to_wstring(i); }}, 48, 144);
    list->select(0);
    theme.apply(*list);
    ElementTree tree(list);
    tree.set_viewport({240, 144});
    tree.set_background(theme.colors().background);
    require(pixel(app, tree, 120, 24) == theme.colors().highlight &&
            list->realized_count() < 10, "Selection fill or virtualization");
    const auto idle = pixel(app, tree, 120, 72);
    tree.pointer({PointerEvent::Kind::move, {16, 72}});
    require(pixel(app, tree, 120, 72) == idle, "Moving the pointer highlighted an unselected row");
    tree.pointer_leave();
    list->set_items(ui::Items::strings({L"London", L"Prague"}));
    list->select(1);
    require(pixel(app, tree, 120, 72) == theme.colors().highlight, "Selection after replacing rows");
    Theme{Appearance{.highContrast = true, .colors = {.window = 0x111111, .windowText = 0xffffff,
        .buttonFace = 0xffffff, .buttonText = 0, .highlight = 0x006600, .highlightText = 0xffffff}}}.apply(*list);
    tree.set_background(0x111111);
    const auto label = pixels(app, tree, 8, 6, 100, 36);
    require(*std::max_element(label.begin(), label.end()) > 0xaaaaaa && pixel(app, tree, 120, 72) == 0x006600,
            "Contrast list label or highlight");
    theme.apply(*list);
    app.graphics().recreate();
    require(pixel(app, tree, 120, 72) == theme.colors().highlight, "Selection after device loss");
}

void popups(Application& app) {
    const Theme theme{Appearance{.dark = true, .animations = false}};
    const auto colors = theme.colors();
    auto picker = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"System", L"Light", L"Dark"}));
    theme.apply(*picker);
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    panel->add(picker);
    ElementTree tree(std::make_shared<ui::PopupHost>(panel));
    tree.set_viewport({200, 260});
    tree.set_background(colors.background);
    tree.update_layout();
    const auto field = picker->viewport_bounds();
    require(field.height >= 21 && pixel(app, tree, 0, 12) == colors.shadow &&
            pixel(app, tree, 1, 12) == colors.darkShadow && pixel(app, tree, 120, 12) == colors.window,
            "Dropdown height or sunken frame");
    picker->set_selected(0);
    require(picker->open(), "Dropdown did not open");
    const auto b = picker->popup().viewport_bounds();
    require(b.width == 198 && b.y == field.height + 1 && b.height == 96 && picker->focused(),
            "Hosted dropdown geometry");
    const auto row = [&](int i) { return pixel(app, tree, 116, b.y + i * 32 + 16); };
    require(row(0) == colors.highlight && row(1) == colors.window, "Selected row is missing");
    tree.pointer({PointerEvent::Kind::move, {80, b.y + 48}});
    require(row(0) == colors.highlight && row(1) == colors.window, "Two rows look selected on hover");
    tree.key({VK_DOWN, true});
    require(picker->selected() == 0 && row(0) == colors.window && row(1) == colors.highlight,
            "Arrow key should move only the preview");
    tree.key({VK_ESCAPE, true});
    require(!picker->expanded() && picker->selected() == 0, "Escape committed the preview");
    picker->open();
    tree.key({VK_DOWN, true});
    tree.key({VK_RETURN, true});
    require(picker->selected() == 1, "Enter did not accept the selection");
    Theme{Appearance{.textScale = 1.5f}}.apply(*picker);
    tree.update_layout();
    require(picker->desired_size().width >= 96 && picker->tokens().fontSize == 16.5f,
            "Dropdown metrics at 150% text size");
    theme.apply(*picker);
    auto trigger = std::make_shared<ui::Menu>(L"Additional commands", ui::Items::strings({L"Copy"}));
    theme.apply(*trigger);
    ElementTree button(trigger);
    button.set_viewport({250, 40});
    button.update_layout();
    require(trigger->desired_size().width > 100, "Menu trigger lost its label width");
    ui::ContextMenu menu(L"Edit", ui::Items::strings({L"Copy"}));
    theme.apply(menu);
    auto editor = std::make_shared<TextBox>(TextBox::Options{.name = L"Filter"});
    ElementWindow window(app, L"Search", 200, 120, editor);
    ui::AutoSuggest suggestions(window, editor, [](std::wstring, ui::AutoSuggest::Reply send) { send({L"London"}); });
    theme.apply(suggestions);
    require(picker->popup().tokens().background == colors.window &&
            suggestions.popup().tokens().background == colors.window &&
            suggestions.popup().tokens().foreground == colors.windowText, "Popup surface role");
}

void window_theme(Application& app) {
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::stack});
    auto title = std::make_shared<Text>(L"Windows Classic", Text::Style{.wrap = true});
    auto button = std::make_shared<ui::Button>(L"Apply", [] {});
    panel->add(title);
    panel->add(button);
    ElementWindow window(app, L"Theme", 260, 140, panel);
    Theme theme{Appearance{.dark = true, .textScale = 1.25f}};
    theme.apply(window);
    require(button->tokens() == theme.tokens() && title->style().fontSize == 13.75f, "Tree styling");
    theme.apply(*title, windowsclassic::TextStyle::headline);
    require(title->style().fontSize == 20 && title->style().wrap &&
            title->style().foreground == theme.colors().foreground, "Headline or application wrapping");
    Theme{Appearance{.highContrast = true, .colors = {.buttonText = 0x258799}}}.apply(window);
    require(title->style().foreground == 0x258799, "High contrast text");

    auto child = std::make_shared<ui::Button>(L"Close", [] {});
    ElementWindow pane(app, L"Pane", 100, 60, child, window.hwnd());
    theme.apply(pane);
    require(child->tokens() == theme.tokens(), "A child window missed its theme");
}

template<class Menu = ui::ContextMenu>
void menu_size([[maybe_unused]] Application& app) {
    if constexpr (requires(Menu& menu) { menu.set_measure({}); }) {
        ElementWindow owner(app, L"Menu size", 240, 160, std::make_shared<Element>());
        owner.show(SW_SHOWNORMAL);
        UpdateWindow(owner.hwnd());
        auto items = ui::Items::strings({L"Print", L"", L"Settings"});
        items.separator = [](std::size_t i) { return i == 1; };
        items.label = [label = items.label](std::size_t i) {
            require(i != 1, "Menu measured a separator label");
            return label(i);
        };
        Menu menu(L"Commands", items);
        const auto size = [&] {
            require(menu.show(owner, {10, 10}), "Context menu did not open");
            const auto row = menu.list().row_bounds(0);
            if (!items.height) {
                require(menu.list().row_bounds(1).height == ui::List::separatorHeight, "Menu resized a separator");
            }
            menu.close();
            return row;
        };
        Theme{Appearance{}}.apply(menu);
        const auto normal = size();
        const Theme large{Appearance{.textScale = 2.25f}};
        large.apply(menu);
        const auto scaled = size();
        require(scaled.height > normal.height, "Menu rows did not grow with the text");
        items.accelerator = [](std::size_t) { return std::wstring{L"Ctrl+F12"}; };
        menu.set_items(items);
        const auto shortcut = size();
        require(shortcut.width > scaled.width, "Menu did not reserve shortcut space");
        items.checked = [](std::size_t) { return true; };
        menu.set_items(items);
        const auto checked = size();
        require(checked.width == shortcut.width, "Classic menus always reserve the check column");
        items.level = [](std::size_t) { return std::size_t{1}; };
        menu.set_items(items);
        require(size().width > checked.width, "Menu did not reserve tree indentation");
        items.height = [](std::size_t) { return 28.f; };
        menu.set_items(items);
        require(size().height == 28, "The theme replaced an explicit row height");
    }
}

void desktop(Application& app) {
    const Theme theme{Appearance{}};
    auto panel = std::make_shared<Element>(ElementLayout{ElementLayout::Kind::canvas});
    auto field = std::make_shared<ui::Dropdown>(L"Theme", ui::Items::strings({L"Light", L"Dark", L"System"}));
    field->set_preferred_size({160, 64});
    field->set_offset({20, 32});
    field->set_selected(1);
    panel->add(field);
    ElementWindow window(app, L"Select menus", 260, 300, panel);
    theme.apply(window);
    window.show(SW_SHOWNORMAL);
    UpdateWindow(window.hwnd());
    for (bool enabled : {true, false}) {
        Theme{Appearance{.animations = enabled}}.apply(*field);
        require(window.focus_element(*field) && field->open(), "Opening a detached popup");
        auto* popup = field->popup_window();
        require(popup && popup->is_open() && field->focused(), "Popup lost keyboard ownership");
        const auto canvas = popup->composition_target().canvas();
        if (!enabled) {
            const auto offset = canvas.Offset();
            require(canvas.Opacity() == 1 && offset.x == 0 && offset.y == 0 && !canvas.Clip(),
                    "Reused popup retained an old animation or clip");
        }
        const auto list = field->popup().viewport_bounds();
        require(std::abs(list.width - 160) <= 1 && std::abs(list.height - 96) <= 1, "Detached list geometry");
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_DOWN, 0);
        SendMessageW(window.hwnd(), WM_KEYDOWN, VK_ESCAPE, 0);
        require(!field->expanded() && field->selected() == 1, "Escape accepted an uncommitted selection");
        if (enabled) {
            // Simulate state left on the visual by a different look.
            canvas.Opacity(.5f);
            canvas.Offset({0, -30, 0});
            canvas.Clip(canvas.Compositor().CreateInsetClip());
        }
    }
    ui::ContextMenu menu(L"Commands", ui::Items::strings({L"Copy", L"Paste"}), 48);
    theme.apply(menu);
    require(menu.show(window, {20, 80}) && menu.list().tokens().background == theme.colors().background,
            "Menu did not inherit the popup surface");
    menu.close();
}
}

int main(int argc, char** argv) try {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    Application app{mode == "--warp" || mode == "--desktop-warp"};
    if (mode.starts_with("--desktop")) {
        menu_size(app);
        desktop(app);
        app.close();
        return 0;
    }
    motion();
    motion_lifetime();
    buttons(app);
    keyboard_focus(app);
    choices(app);
    ranges(app);
    progress(app);
    disabled_rich_text(app);
    editing(app);
    scrollbars(app);
    dropdown_size(app);
    row_focus(app);
    rows(app);
    popups(app);
    window_theme(app);
    app.close();
    return 0;
} catch (const winrt::hresult_error& error) {
    std::wcerr << error.message().c_str() << L'\n';
    return 1;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
