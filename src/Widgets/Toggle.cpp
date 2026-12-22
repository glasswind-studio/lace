#include <Widgets/Toggle.hpp>

LDiv toggle(std::string_view id, std::string_view label, bool& isOn,
            std::function<void(bool)> onChange) {
    return toggle_switch(id, label, isOn, std::move(onChange), false);
}
