#pragma once
#include <gui/dialogs/dialog_menu_virtual.hpp>

namespace print_review {
// Indices are stable wire codes shared with Local Connect and MGMT.
inline constexpr const char *choices[] = { "Skip", "Bed adhesion", "Spaghetti", "Filament issue", "Layer shift", "Wrong file or material", "Machine fault", "Other" };
inline uint8_t ask_reason(const char *title) {
    const auto selected = dialog_menu_virtual::execute({
        .title = string_view_utf8::MakeCPUFLASH(title),
        .item_count = std::size(choices),
        .focused_item = 0,
        .setup_f = [](int index, dialog_menu_virtual::ItemVariant &variant) {
            auto &item = variant.emplace<dialog_menu_virtual::MenuItem>();
            item.SetLabel(string_view_utf8::MakeCPUFLASH(choices[index]));
        },
    });
    return selected && *selected > 0 ? *selected : 0;
}
} // namespace print_review
