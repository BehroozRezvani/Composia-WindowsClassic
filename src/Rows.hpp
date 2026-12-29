#pragma once

#include <composia/WindowsClassic.hpp>
#include <composia/List.hpp>
#include <utility>

namespace composia::windowsclassic::detail {
layout::Size measure_menu(const controls::List&, float fontSize);

struct RowPainters {
    controls::List::RowRenderer row, focus;
};
RowPainters rows(const controls::List&, const Theme&, bool popup);
// Older 0.4 SDKs draw a row only behind its content.
void set_rows(auto& control, RowPainters painters) {
    if constexpr (requires { control.set_row_renderer(painters.row, painters.focus); }) {
        control.set_row_renderer(std::move(painters.row), std::move(painters.focus));
    } else {
        control.set_row_renderer([painters = std::move(painters)](auto&&... row) {
            painters.row(row...);
            painters.focus(row...);
        });
    }
}
}
