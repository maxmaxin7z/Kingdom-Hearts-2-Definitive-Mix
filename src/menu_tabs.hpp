#pragma once
#include <filesystem>\n#include <cstdint>
namespace kh2dm {
struct MenuShellState {
 int activeTab=0;
 int activeSubTab[4]{0,0,0,0};
 bool railCollapsed=false;
 bool fillScreen=true;
 float uiScale=1.0f;
 char search[160]{};\n char candidateId[64]="Candidate_HP";\n std::uint32_t candidateAddress=0;\n std::uint32_t candidateSize=4;
 int resolution=2;
 int aspectRatio=0;
 float customAspect=16.0f/9.0f;
 float fpsLimit=60.0f;
 bool unlimitedFps=false;
 bool popoutCosmetic=false, popoutInput=false, popoutMod=false;
 bool popoutAudio=false, popoutHud=false, popoutDiagnostics=false;
};
bool load_menu_shell_state(const std::filesystem::path& ini, MenuShellState& state);
bool save_menu_shell_state(const std::filesystem::path& ini, const MenuShellState& state);
bool begin_menu_shell(MenuShellState& state, const std::filesystem::path& ini);
void end_menu_shell();
void render_menu_popouts(MenuShellState& state, const std::filesystem::path& ini);
}
