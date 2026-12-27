#include <composia/WindowsClassic.hpp>
#include <composia/Application.hpp>
#include <composia/Controls.hpp>
#include <composia/ElementWindow.hpp>
#include <composia/Panel.hpp>
#include <composia/ScopedSurfaceDraw.hpp>
#include <composia/Text.hpp>
#include <algorithm>
#include <cmath>

using namespace composia;
namespace ui = composia::controls;

namespace {
using Kind = ElementLayout::Kind;
using Axis = layout::Axis;
using Align = layout::Align;

auto row(float gap) {
    return std::make_shared<Element>(ElementLayout{.kind = Kind::flex, .axis = Axis::horizontal,
        .gap = gap, .crossAlign = Align::center});
}

auto stack(float gap) {
    return std::make_shared<Element>(ElementLayout{.kind = Kind::stack, .gap = gap});
}

using namespace windowsclassic;

using Color = std::uint32_t;

void edge(ScopedSurfaceDraw& draw, layout::Size size, float inset, Color first, Color last) {
    const float right = size.width - inset, bottom = size.height - inset;
    if (right < inset + 2 || bottom < inset + 2) { return; }
    auto* dc = draw.context().get();
    auto light = draw.solid_brush(first);
    auto dark = draw.solid_brush(last);
    dc->FillRectangle({inset, inset, right, inset + 1}, light);
    dc->FillRectangle({inset, inset, inset + 1, bottom}, light);
    dc->FillRectangle({right - 1, inset, right, bottom}, dark);
    dc->FillRectangle({inset, bottom - 1, right, bottom}, dark);
}

void sunken(ScopedSurfaceDraw& draw, layout::Size size, const ColorScheme& c) {
    edge(draw, size, 0, c.shadow, c.highlight3d);
    edge(draw, size, 1, c.darkShadow, c.background);
}

Color gradient(Color a, Color b, float t) {
    const auto channel = [&](int shift) {
        return static_cast<Color>(std::lerp(float((a >> shift) & 255), float((b >> shift) & 255), t));
    };
    return channel(16) << 16 | channel(8) << 8 | channel(0);
}

// Draw the preview at its actual size. The patterns are generated locally.
void wallpaper(ScopedSurfaceDraw& draw, layout::Size s, std::size_t picture, const Theme& theme) {
    const auto c = theme.colors();
    auto* dc = draw.context().get();
    dc->FillRectangle({0, 0, s.width, s.height}, draw.solid_brush(theme.high_contrast() ? c.window : 0x008080));
    if (theme.high_contrast() || picture == 0 || s.width < 8 || s.height < 8) { return; }
    if (picture == 3) {
        for (float y = 0; y < s.height; y += 16) {
            for (float x = 0; x < s.width; x += 16) {
                dc->FillRectangle({x, y, x + 16, y + 16}, draw.solid_brush(0x405695));
                dc->FillRectangle({x + 1, y + 1, x + 16, y + 16}, draw.solid_brush(0x192c59));
                dc->FillRectangle({x + 1, y + 1, x + 15, y + 15}, draw.solid_brush(0x334877));
            }
        }
        return;
    }
    const bool sunset = picture == 1;
    const float horizon = std::floor(s.height * .68f);
    for (float y = 0; y < s.height; ++y) {
        const float t = y < horizon ? y / horizon : (s.height - y) / (s.height - horizon);
        const auto shade = sunset ? gradient(0x31245e, 0xffaa68, t) : gradient(0x06132d, 0x32719d, t);
        dc->FillRectangle({0, y, s.width, y + 1}, draw.solid_brush(shade));
    }
    if (!sunset) {
        for (int i = 1; i <= 84; ++i) {
            const float x = std::floor(s.width * ((i * 173) % 277) / 277);
            const float y = std::floor(horizon * ((i * i * 71) % 137) / 137);
            dc->FillRectangle({x, y, x + 1, y + 1}, draw.solid_brush(0xffffff));
        }
    }
    const float sun = std::floor(s.width * .835f);
    const float radius = std::min(22.f, s.height * .11f);
    dc->FillEllipse({{sun, horizon * .58f}, radius, radius}, draw.solid_brush(sunset ? 0xffe199 : 0xbceaff));
    for (float x = 0; x < s.width; x += 2) {
        const float peaks = std::abs(std::sin(x * .023f) + .39f * std::sin(x * .065f));
        const float ridge = std::floor(horizon * (.82f - .16f * peaks));
        const float foothills = std::floor(horizon * (.89f + .09f * std::sin(x * .042f)));
        dc->FillRectangle({x, ridge, x + 2, horizon}, draw.solid_brush(sunset ? 0x764677 : 0x19416b));
        dc->FillRectangle({x, foothills, x + 2, horizon}, draw.solid_brush(sunset ? 0x392b57 : 0x102144));
    }
    for (float y = horizon + 1; y < s.height; y += 3) {
        const float x = sun + std::round(std::sin(y * 3) * 11);
        const float width = std::round(15 + 9 * std::sin(y * .23f));
        dc->FillRectangle({x - width, y, x + width, y + 1}, draw.solid_brush(0xffffff, .45f));
    }
}

struct Settings {
    std::wstring title;
    std::size_t scheme{}, picture{}, position{};
    int progress{};
    bool visible{}, busy{};
    bool operator==(const Settings&) const = default;
};

int gallery(Application& app, int show, bool smoke) {
    auto page = std::make_shared<Element>(ElementLayout{.kind = Kind::stack, .gap = 12,
        .padding = layout::Insets::all(12)});
    auto scroll = std::make_shared<ui::ScrollView>(L"Display properties");
    scroll->set_content(page);
    auto preview = std::make_shared<Panel>(Panel::Painter{});
    preview->set_preferred_size({128, 196});
    page->add(preview);
    auto sample = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.kind = Kind::stack,
        .gap = 10, .padding = {4, 4, 4, 14}});
    auto bar = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.padding = {4, 2, 4, 3}});
    auto caption = std::make_shared<Text>(L"");
    bar->add(caption);
    auto box = std::make_shared<Element>(ElementLayout{.kind = Kind::stack, .gap = 7, .padding = {10, 0, 10, 0}});
    auto percent = std::make_shared<Text>(L"");
    auto meter = std::make_shared<ui::Progress>(L"Sample progress", 0, 100);
    meter->set_preferred_size({64, 16});
    box->add(percent);
    box->add(meter);
    sample->add(bar);
    sample->add(box);
    preview->add(sample);

    std::vector<std::shared_ptr<Panel>> groups, legends;
    auto group = [&](const wchar_t* title) {
        auto frame = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.kind = Kind::stack,
            .gap = 9, .padding = {12, 0, 12, 12}});
        auto heading = row(0);
        auto label = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.padding = {3, 0, 3, 0}});
        label->add(std::make_shared<Text>(title));
        heading->add(label);
        frame->add(heading);
        page->add(frame);
        groups.push_back(frame);
        legends.push_back(label);
        return frame;
    };
    auto desktop = group(L"Desktop");
    auto picturesModel = ui::Items::strings({L"Teal", L"Sunset lake", L"Midnight", L"Blue tiles"});
    float rowHeight = 17;
    picturesModel.height = [&rowHeight](std::size_t) { return rowHeight; };
    auto background = std::make_shared<ui::List>(L"Background", std::move(picturesModel), rowHeight, 68);
    auto frame = std::make_shared<Panel>(Panel::Painter{}, ElementLayout{.padding = layout::Insets::all(2)});
    frame->add(background);
    auto pictures = stack(4);
    pictures->add(std::make_shared<Text>(L"Background:"));
    pictures->add(frame);
    auto scheme = std::make_shared<ui::Dropdown>(L"Color scheme",
        ui::Items::strings({L"Windows Standard", L"Windows Classic", L"Classic Dark", L"System"}), 17);
    auto title = std::make_shared<TextBox>(TextBox::Options{.name = L"Window title", .maxLength = 40});
    auto details = stack(5);
    details->add(std::make_shared<Text>(L"Color scheme:"));
    details->add(scheme);
    details->add(std::make_shared<Text>(L"Window title:"));
    details->add(title);
    auto columns = std::make_shared<Element>(ElementLayout{.kind = Kind::grid, .gap = 16, .columns = 2});
    columns->add(pictures);
    columns->add(details);
    desktop->add(columns);

    auto groupBox = group(L"Sample window");
    auto position = std::make_shared<ui::RadioGroup>(L"Position", std::vector<std::wstring>{L"Left", L"Center", L"Right"},
                                                     1, Axis::horizontal);
    for (auto& choice : position->children()) { choice->set_flex_grow(1); }
    auto place = row(18);
    // Opt into the compact sizes reported by the Classic label renderers.
    for (auto& option : position->children()) { option->set_preferred_size({}); }
    scheme->set_preferred_size({});
    position->set_flex_grow(1);
    auto placeLabel = std::make_shared<Text>(L"Position:");
    placeLabel->set_flex_shrink(false);
    place->add(placeLabel);
    place->add(position);
    groupBox->add(place);
    auto slider = std::make_shared<ui::Slider>(L"Progress", 0, 100, 64, 1, 10);
    slider->set_flex_grow(1);
    auto amount = std::make_shared<Text>(L"");
    auto progress = row(12);
    progress->add(std::make_shared<Text>(L"Progress:"));
    progress->add(slider);
    progress->add(amount);
    groupBox->add(progress);
    auto visible = std::make_shared<ui::Toggle>(L"Show window");
    auto busy = std::make_shared<ui::Toggle>(L"Indeterminate");
    auto switches = row(18);
    switches->add(visible);
    switches->add(busy);
    groupBox->add(switches);

    const Settings defaults{L"File transfer", 0, 1, 1, 64, true, false};
    auto saved = defaults;
    auto current = [&] {
        return Settings{title->text(), scheme->selected().value_or(0), background->selected().value_or(0),
                        position->selected(), static_cast<int>(std::lround(slider->value())), visible->checked(), busy->checked()};
    };
    auto read = [&](const Settings& value) {
        title->set_text(value.title);
        scheme->set_selected(value.scheme);
        background->select(value.picture);
        // A disabled group rejects selection, even when restoring saved settings.
        position->set_enabled(true);
        position->select(value.position);
        position->set_enabled(value.visible);
        slider->set_value(value.progress);
        visible->set_checked(value.visible);
        busy->set_checked(value.busy);
    };
    read(defaults);
    auto status = std::make_shared<Text>(L"");
    status->set_flex_grow(1);
    auto restore = std::make_shared<ui::Button>(L"Defaults", [&] { read(defaults); status->set_text(L""); });
    auto revert = std::make_shared<ui::Button>(L"Revert", [&] { read(saved); status->set_text(L""); });
    auto apply = std::make_shared<ui::Button>(L"Apply", [&] {
        saved = current();
        status->set_text(L"Applied to preview");
    });
    for (auto& button : {restore, revert, apply}) { button->set_preferred_size({}); }
    visible->set_preferred_size({});
    busy->set_preferred_size({});
    slider->set_preferred_size({96, 24});
    auto actions = row(6);
    actions->add(restore);
    actions->add(status);
    actions->add(revert);
    actions->add(apply);
    page->add(actions);

    ElementWindow window(app, L"Display Properties", 516, 532, scroll);
    auto update = [&] {
        const auto state = current();
        if (state != saved) { status->set_text(L""); }
        auto alignment = state.position == 0 ? Align::start : state.position == 1 ? Align::center : Align::end;
        preview->set_layout({.kind = Kind::flex, .axis = Axis::horizontal, .padding = layout::Insets::all(16),
                             .crossAlign = Align::center, .mainAlign = alignment});
        sample->set_collapsed(!state.visible);
        caption->set_text(state.title);
        amount->set_text(std::to_wstring(state.progress) + L"%");
        percent->set_text(state.busy ? L"Working..." : std::wstring{amount->text()} + L" complete");
        meter->set_value(state.busy ? std::nullopt : std::optional<double>{double(state.progress)});
        slider->set_enabled(state.visible && !state.busy);
        busy->set_enabled(state.visible);
        position->set_enabled(state.visible);
        title->set_enabled(state.visible);
        preview->invalidate();
    };
    auto restyle = [&] {
        auto appearance = app.appearance();
        const auto mode = scheme->selected().value_or(0);
        if (mode != 3) { appearance.dark = mode == 2; }
        auto colors = appearance.dark ? ColorScheme::dark() : ColorScheme::light();
        if (mode == 1) {
            colors.background = 0xc0c0c0;
            colors.highlight = 0x000080;
            colors.light3d = 0xdfdfdf;
        }
        const Theme theme{appearance, colors};
        colors = theme.colors();
        const bool contrast = theme.high_contrast();
        theme.apply(window);
        rowHeight = std::ceil(17 * appearance.textScale);
        background->refresh_heights({0, background->items().count});
        background->set_preferred_size({96, rowHeight * 4});
        columns->set_layout({.kind = Kind::grid, .gap = 16, .columns = appearance.textScale > 1.4f ? 1u : 2u});
        theme.apply(*visible, ToggleStyle::toggleSwitch);
        theme.apply(*apply, ButtonStyle::defaultButton);
        theme.apply(*caption, TextStyle::title);
        auto style = caption->style();
        style.foreground = colors.highlightText;
        caption->set_style(style);
        sample->set_preferred_size({216 * appearance.textScale, 0});
        sample->set_painter([colors](ScopedSurfaceDraw& draw, layout::Size s) {
            draw.context()->FillRectangle({0, 0, s.width, s.height}, draw.solid_brush(colors.background));
            edge(draw, s, 0, colors.light3d, colors.darkShadow);
            edge(draw, s, 1, colors.highlight3d, colors.shadow);
        });
        bar->set_painter([colors, flat = contrast || mode == 1](ScopedSurfaceDraw& draw, layout::Size s) {
            const float step = std::max(1.f, std::ceil(s.width / 64));
            for (float x = 0; x < s.width; x += step) {
                auto color = flat ? colors.highlight : gradient(colors.highlight, 0x98b4e2, x / s.width);
                draw.context()->FillRectangle({x, 0, x + step, s.height}, draw.solid_brush(color));
            }
        });
        frame->set_painter([colors](ScopedSurfaceDraw& draw, layout::Size s) {
            draw.context()->FillRectangle({0, 0, s.width, s.height}, draw.solid_brush(colors.window));
            sunken(draw, s, colors);
        });
        preview->set_painter([theme, background](ScopedSurfaceDraw& draw, layout::Size s) {
            wallpaper(draw, s, background->selected().value_or(0), theme);
            sunken(draw, s, theme.colors());
        });
        for (auto& panel : groups) {
            panel->set_painter([colors, scale = appearance.textScale](ScopedSurfaceDraw& draw, layout::Size s) {
                auto* dc = draw.context().get();
                const float y = std::round(6 * scale);
                if (s.width <= 3 || s.height <= y + 3) { return; }
                dc->DrawRectangle({1.5f, y + 1.5f, s.width - .5f, s.height - .5f}, draw.solid_brush(colors.highlight3d));
                dc->DrawRectangle({.5f, y + .5f, s.width - 1.5f, s.height - 1.5f}, draw.solid_brush(colors.shadow));
            });
        }
        for (auto& label : legends) {
            label->set_painter([colors](ScopedSurfaceDraw& draw, layout::Size s) {
                draw.context()->FillRectangle({0, 0, s.width, s.height}, draw.solid_brush(colors.background));
            });
        }
        update();
    };
    auto renamed = title->on_text_changed(update);
    auto moved = position->on_selection([&](auto) { update(); });
    auto changed = background->on_selection([&](auto) { update(); });
    auto shown = visible->on_change([&](bool) { update(); });
    auto tracked = slider->on_change([&](double) { update(); });
    auto animated = busy->on_change([&](bool) { update(); });
    auto colors = scheme->on_selection([&](auto) { restyle(); });
    auto system = app.on_appearance_changed([&](const Appearance&) { restyle(); });
    restyle();
    if (smoke) {
        auto& tree = window.elements();
        const auto press = [&](const auto& button) {
            tree.focus(button.get());
            tree.key({VK_SPACE, true});
            tree.key({VK_SPACE, false});
        };
        tree.set_viewport({516, 532});
        tree.update_layout();
        slider->set_value(37);
        press(apply);
        slider->set_value(19);
        press(revert);
        if (meter->value() != 37 || current() != saved) { return 1; }
        position->select(0);
        press(visible);
        press(apply);
        press(visible);
        position->select(2);
        press(visible);
        press(revert);
        if (meter->value() != 37 || current() != saved || position->enabled()) { return 1; }
        press(restore);
        if (current() != defaults || !position->enabled()) { return 1; }
        press(busy);
        if (meter->value() || slider->enabled()) { return 1; }
        press(busy);
        for (int i : {1, 2, 3, 0}) {
            scheme->set_selected(i);
            background->select(i);
            position->select(i % 3);
            (void)window.snapshot({0, 0, 516, 532});
        }
        return 0;
    }
    window.show(show);
    return app.run();
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int show) try {
    const std::wstring_view mode{args};
    Application app{mode == L"--smoke-warp"};
    const int result = gallery(app, show, mode == L"--smoke" || mode == L"--smoke-warp");
    app.close();
    return result;
} catch (...) {
    LOG_CAUGHT_EXCEPTION();
    return 1;
}
