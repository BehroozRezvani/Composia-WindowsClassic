#pragma once

#include <composia/WindowsClassic.hpp>
#include <composia/List.hpp>

namespace composia::windowsclassic::detail {
controls::List::RowRenderer rows(const controls::List&, const Theme&, bool popup);
}
