#include "ui/menu.hpp"
#include <imgui.h>

namespace iv {
void Menu::drawOnlinePage() {
    ImGui::TextWrapped("No online provider configured. Aurora IV's story-mode features are available from the other pages.");
}
}
