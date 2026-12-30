#include "iso_reader.hpp"
#include "archive_extractor.hpp"
#include "vfs.hpp"
#include "kh2dm_core.hpp"
#include "renderer_dx11.hpp"
#include <Windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <d3d11.h>
#include <dxgi.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <chrono>
#include <string>
#include <cstdlib>
#include <algorithm>
#include <vector>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
#include "backends/imgui_impl_dx11.h"
#pragma comment(lib,"Comdlg32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
namespace fs = std::filesystem;
namespace {
HWND window{};
ID3D11Device* device{};
ID3D11DeviceContext* context{};
IDXGISwapChain* swap{};
ID3D11RenderTargetView* target{};
fs::path root, config, cache, isoPath;
std::string serial;
bool menuOpen = true, fullscreen = false, running = true;
LONG_PTR oldStyle{};
WINDOWPLACEMENT oldPlacement{sizeof(WINDOWPLACEMENT)};
std::unique_ptr<kh2dm::Vfs> vfs;
std::unique_ptr<kh2dm::RendererDx11> renderer;
kh2dm::RuntimeState runtimeState{};
std::string rawPreviewStatus = "No raw slice loaded";
std::string selectedEntry;
std::wstring widen(const std::string& value) {
 if (value.empty()) return {};
 const int count = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
 std::wstring result(count, L'\0');
 MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, result.data(), count);
 result.pop_back();
 return result;
}
std::string narrow(const std::wstring& value) {
 if (value.empty()) return {};
 const int count = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
 std::string result(count, '\0');
 WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, result.data(), count, nullptr, nullptr);
 result.pop_back();
 return result;
}
void log_error(const std::string& message) {
 std::error_code ec;
 fs::create_directories(root / "logs", ec);
 std::ofstream out(root / "logs" / kh2dm::error_log_filename(std::chrono::system_clock::now()), std::ios::app);
 out << message << "\n";
 if (ec) out << "Log directory error " << ec.value() << ": " << ec.message() << "\n";
}
void save_settings() {
 std::error_code ec;
 fs::create_directories(config, ec);
 std::ofstream out(config / "kh2dm.ini", std::ios::trunc);
 out << "iso_path=" << narrow(isoPath.wstring()) << "\n"
     << "disc_serial=" << serial << "\n"
     << "archive=cache/kh2.otr\n"
     << "skip_prologue=" << (runtimeState.skip_prologue ? "true" : "false") << "\n";
}
fs::path pick_iso() {
 wchar_t file[32768]{};
 OPENFILENAMEW ofn{};
 ofn.lStructSize = sizeof(ofn);
 ofn.hwndOwner = window;
 ofn.lpstrFilter = L"PlayStation 2 ISO (*.iso;*.bin)\0*.iso;*.bin\0All files\0*.*\0\0";
 ofn.lpstrFile = file;
 ofn.nMaxFile = 32768;
 ofn.lpstrTitle = L"Select your legally obtained Kingdom Hearts II ISO";
 ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
 return GetOpenFileNameW(&ofn) ? fs::path(file) : fs::path{};
}
void release_target() {
 if (target) { target->Release(); target = nullptr; }
}
void create_target() {
 ID3D11Texture2D* back = nullptr;
 if (SUCCEEDED(swap->GetBuffer(0, IID_PPV_ARGS(&back)))) {
  device->CreateRenderTargetView(back, nullptr, &target);
  back->Release();
 }
}
void resize(UINT width, UINT height) {
 if (!swap || !width || !height) return;
 context->OMSetRenderTargets(0, nullptr, nullptr);
 release_target();
 if (SUCCEEDED(swap->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0))) {
  create_target();
  if (renderer) renderer->resize(width, height);
 }
}
bool init_d3d() {
 DXGI_SWAP_CHAIN_DESC desc{};
 desc.BufferCount = 2;
 desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
 desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
 desc.OutputWindow = window;
 desc.SampleDesc.Count = 1;
 desc.Windowed = TRUE;
 desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
 D3D_FEATURE_LEVEL level{};
 const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1};
 const HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
  D3D11_SDK_VERSION, &desc, &swap, &device, &level, &context);
 if (FAILED(hr)) return false;
 create_target();
 return target != nullptr;
}
void shutdown_d3d() {
 release_target();
 if (swap) { swap->Release(); swap = nullptr; }
 if (context) { context->Release(); context = nullptr; }
 if (device) { device->Release(); device = nullptr; }
}
bool import_iso() {
 const auto chosen = pick_iso();
 if (chosen.empty()) return false;
 kh2dm::IsoReader reader;
 if (!reader.open(chosen)) {
  MessageBoxW(window, L"This is not a readable ISO9660 image.", L"ISO error", MB_ICONERROR);
  return false;
 }
 const auto id = reader.system_serial();
 if (!id) {
  MessageBoxW(window, L"SYSTEM.CNF does not contain a supported Kingdom Hearts II serial.", L"Unsupported disc", MB_ICONERROR);
  return false;
 }
 kh2dm::ExtractResult result;
 std::string error;
 if (!kh2dm::extract_archive(reader, cache, result, error)) {
  log_error(error);
  MessageBoxW(window, widen(error).c_str(), L"Extraction failed", MB_ICONERROR);
  return false;
 }
 isoPath = fs::absolute(chosen);
 serial = *id;
 save_settings();
 return true;
}
void toggle_fullscreen() {
 if (!fullscreen) {
  oldPlacement.length = sizeof(oldPlacement);
  GetWindowPlacement(window, &oldPlacement);
  oldStyle = GetWindowLongPtrW(window, GWL_STYLE);
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
  SetWindowLongPtrW(window, GWL_STYLE, oldStyle & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
  SetWindowPos(window, HWND_TOP, monitor.rcMonitor.left, monitor.rcMonitor.top,
   monitor.rcMonitor.right - monitor.rcMonitor.left, monitor.rcMonitor.bottom - monitor.rcMonitor.top, SWP_FRAMECHANGED);
 } else {
  SetWindowLongPtrW(window, GWL_STYLE, oldStyle);
  SetWindowPlacement(window, &oldPlacement);
  SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
 }
 fullscreen = !fullscreen;
}
void relaunch_notice() {
 MessageBoxW(window, L"ISO imported and cache/kh2.otr built successfully. kh2dm will now close. Please relaunch kh2dm.exe to play.",
  L"ISO import complete", MB_OK | MB_ICONINFORMATION);
 running = false;
 PostQuitMessage(0);
}
LRESULT WINAPI wndproc(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
 if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(handle, message, wparam, lparam)) return 1;
 switch (message) {
 case WM_SIZE:
  if (device && wparam != SIZE_MINIMIZED) resize(LOWORD(lparam), HIWORD(lparam));
  return 0;
 case WM_MOUSEWHEEL:
  if (renderer && !menuOpen) renderer->mouse_wheel(GET_WHEEL_DELTA_WPARAM(wparam));
  return 0;
 case WM_SYSCOMMAND:
  if ((wparam & 0xfff0) == SC_KEYMENU) return 0;
  break;
 case WM_HOTKEY:
  if (wparam == 1) { menuOpen = !menuOpen; return 0; }
  if (wparam == 2) { toggle_fullscreen(); return 0; }
  break;
 case WM_DESTROY:
  PostQuitMessage(0);
  return 0;
 }
 return DefWindowProcW(handle, message, wparam, lparam);
}
void open_folder(const fs::path& path) {
 std::error_code ec;
 fs::create_directories(path, ec);
 ShellExecuteW(window, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
void load_raw_slice(const kh2dm::VfsEntry& entry) {
 if (isoPath.empty()) { rawPreviewStatus = "Select/import an ISO first"; return; }
 kh2dm::IsoReader reader;
 if (!reader.open(isoPath)) { rawPreviewStatus = "Could not open source ISO"; return; }
 const auto img = reader.find("KH2.IMG");
 if (!img) { rawPreviewStatus = "KH2.IMG was not found in the ISO"; return; }
 constexpr std::size_t preview_bytes = 4096;
 const std::size_t amount = static_cast<std::size_t>(std::min<std::uint64_t>(entry.size, preview_bytes));
 std::vector<std::uint8_t> bytes(amount);
 if (!reader.read_entry_bytes(*img, entry.source_offset, bytes.data(), bytes.size())) {
  rawPreviewStatus = "ISO slice read failed: " + reader.last_error();
  return;
 }
 rawPreviewStatus = "Read " + std::to_string(bytes.size()) + " bytes from ISO KH2.IMG at offset " +
  std::to_string(entry.source_offset) + " (bounded preview only)";
}
void render_menu() {
 ImGui::SetNextWindowSize(ImVec2(680, 720), ImGuiCond_FirstUseEver);
 if (ImGui::Begin("KH2DM MENU", &menuOpen)) {
  ImGui::Text("Active disc serial: %s", serial.empty() ? "Unknown" : serial.c_str());
  ImGui::Text("Archive: %s", narrow(cache.wstring()).c_str());
  ImGui::Text("Mounted entries: %zu", vfs ? vfs->list_entries().size() : 0);
  ImGui::Text("New Save Start: %s", runtimeState.skip_prologue ? "Sora (Skip Prologue)" : "Roxas (Play Prologue)");
  ImGui::Separator();
  if (ImGui::CollapsingHeader("Renderer", ImGuiTreeNodeFlags_DefaultOpen) && renderer) {
   bool wire = renderer->wireframe();
   if (ImGui::Checkbox("Wireframe", &wire)) renderer->set_wireframe(wire);
   bool vsync = renderer->vsync();
   if (ImGui::Checkbox("VSync", &vsync)) renderer->set_vsync(vsync);
   ImGui::SameLine();
   if (ImGui::Button("Reset Camera")) renderer->reset_camera();
   ImGui::Text("Texture source: %s", renderer->texture_source().c_str());
   ImGui::Text("FPS: %.1f  Frame time: %.2f ms", renderer->fps(), renderer->frame_ms());
   ImGui::TextDisabled("Viewport controls while menu is closed: WASD/QE, right-drag orbit, wheel zoom, R reset");
  }
  ImGui::Separator();
  ImGui::TextUnformatted("Mounted VFS / Asset Browser");
  ImGui::TextDisabled("Priority: kosmetics/ > mods/ > voices_en/ > cache/");
  if (ImGui::BeginChild("assets", ImVec2(0, 190), true)) {
   if (vfs) {
    for (const auto& item : vfs->list_entries()) {
     const auto resolved = vfs->resolve(item);
     const char* layer = resolved ? (resolved->packed ? "cache/" :
      (resolved->source.string().find("kosmetics") != std::string::npos ? "kosmetics/" :
       resolved->source.string().find("mods") != std::string::npos ? "mods/" : "voices_en/")) : "unresolved";
     const std::string label = item + "  [" + layer + "]";
     if (ImGui::Selectable(label.c_str(), selectedEntry == item)) selectedEntry = item;
    }
   }
  }
  ImGui::EndChild();
  if (vfs && !selectedEntry.empty()) {
   const auto selected = vfs->resolve(selectedEntry);
   if (selected) {
    ImGui::Text("Selected: %s", selected->path.c_str());
    ImGui::Text("Hash32: 0x%08X  Hash16: 0x%04X", selected->hash32, selected->hash16);
    ImGui::Text("Offset: 0x%08X (%u)  Size: %llu  Flags: 0x%04X",
     selected->source_offset, selected->source_offset, static_cast<unsigned long long>(selected->size), selected->flags);
    if (selected->packed && ImGui::Button("Load Raw Slice Preview")) load_raw_slice(*selected);
   }
  }
  ImGui::TextWrapped("%s", rawPreviewStatus.c_str());
  ImGui::Separator();
  if (ImGui::Button("New Save")) ImGui::OpenPopup("Skip Prologue?");
  if (ImGui::BeginPopupModal("Skip Prologue?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
   ImGui::TextWrapped("Skipping the prologue starts directly when you first take control of Sora.");
   if (ImGui::Button("Yes, Skip Prologue")) {
    runtimeState.skip_prologue = true;
    kh2dm::write_skip_prologue(config / "kh2dm.ini", true);
    save_settings();
    ImGui::CloseCurrentPopup();
   }
   ImGui::SameLine();
   if (ImGui::Button("No, Play Prologue")) {
    runtimeState.skip_prologue = false;
    kh2dm::write_skip_prologue(config / "kh2dm.ini", false);
    save_settings();
    ImGui::CloseCurrentPopup();
   }
   if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
   ImGui::EndPopup();
  }
  if (ImGui::Button("Import / Rebuild ISO Cache")) {
   if (import_iso()) {
    vfs = std::make_unique<kh2dm::Vfs>(root);
    if (renderer) renderer->initialize(device, context, vfs.get());
    relaunch_notice();
   }
  }
  ImGui::SameLine();
  if (ImGui::Button("Open Data Folder")) open_folder(root);
  if (ImGui::Button("Open Logs Folder")) open_folder(root / "logs");
  ImGui::SameLine();
  if (ImGui::Button("Close Menu")) menuOpen = false;
  if (ImGui::Button("Quit")) { running = false; PostQuitMessage(0); }
 }
 ImGui::End();
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
 CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
 wchar_t module[32768]{};
 GetModuleFileNameW(nullptr, module, 32768);
 const fs::path portable = fs::path(module).parent_path();
 auto writable = [](const fs::path& directory) {
  std::error_code ec;
  fs::create_directories(directory, ec);
  if (ec) return false;
  const fs::path probe = directory / L".kh2dm_write_test.tmp";
  HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  CloseHandle(file);
  DeleteFileW(probe.c_str());
  return true;
 };
 if (writable(portable)) {
  root = portable;
 } else {
  wchar_t* local = nullptr;
  size_t length = 0;
  if (_wdupenv_s(&local, &length, L"LOCALAPPDATA") != 0 || !local || !*local) {
   if (local) free(local);
   MessageBoxW(nullptr, L"Cannot find a writable application data directory.", L"KH2DM startup error", MB_ICONERROR);
   CoUninitialize();
   return 1;
  }
  root = fs::path(local) / L"kh2dm";
  free(local);
  if (!writable(root)) {
   MessageBoxW(nullptr, L"Cannot create a writable KH2DM data directory under LocalAppData.", L"KH2DM startup error", MB_ICONERROR);
   CoUninitialize();
   return 1;
  }
 }
 config = root / "config";
 cache = root / "cache" / "kh2.otr";
 WNDCLASSEXW wc{sizeof(wc)};
 wc.lpfnWndProc = wndproc;
 wc.hInstance = instance;
 wc.lpszClassName = L"KH2DM_DX11";
 wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
 wc.hbrBackground = nullptr;
 RegisterClassExW(&wc);
 window = CreateWindowW(wc.lpszClassName, L"Kingdom Hearts II Definitive Mix", WS_OVERLAPPEDWINDOW,
  CW_USEDEFAULT, CW_USEDEFAULT, 1280, 800, nullptr, nullptr, instance, nullptr);
 if (!window) { CoUninitialize(); return 1; }
 if (!init_d3d()) {
  MessageBoxW(window, L"Direct3D 11 initialization failed.", L"KH2DM", MB_ICONERROR);
  DestroyWindow(window);
  CoUninitialize();
  return 1;
 }
 RegisterHotKey(window, 1, MOD_NOREPEAT, VK_ESCAPE);
 RegisterHotKey(window, 2, MOD_NOREPEAT, VK_F11);
 ShowWindow(window, show);
 UpdateWindow(window);
 IMGUI_CHECKVERSION();
 ImGui::CreateContext();
 ImGui::StyleColorsDark();
 ImGui_ImplWin32_Init(window);
 ImGui_ImplDX11_Init(device, context);
 std::ifstream in(config / "kh2dm.ini");
 std::string line;
 while (std::getline(in, line)) {
  const auto separator = line.find('=');
  if (separator != std::string::npos && line.substr(0, separator) == "disc_serial") serial = line.substr(separator + 1);
 }
 if (!fs::is_regular_file(cache)) {
  if (import_iso()) relaunch_notice();
  else menuOpen = true;
 } else {
  vfs = std::make_unique<kh2dm::Vfs>(root);
  if (vfs->packed_entries().empty()) log_error("Existing KH2 cache archive is invalid.");
 }
 runtimeState.skip_prologue = kh2dm::read_skip_prologue(config / "kh2dm.ini");
 renderer = std::make_unique<kh2dm::RendererDx11>();
 if (!renderer->initialize(device, context, vfs.get())) log_error("DirectX 11 renderer initialization failed; procedural viewport unavailable.");
 RECT client{};
 GetClientRect(window, &client);
 renderer->resize(static_cast<UINT>(client.right), static_cast<UINT>(client.bottom));
 MSG message{};
 auto previous = std::chrono::steady_clock::now();
 while (running) {
  while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
   if (message.message == WM_QUIT) { running = false; break; }
   TranslateMessage(&message);
   DispatchMessageW(&message);
  }
  if (!running) break;
  const auto now = std::chrono::steady_clock::now();
  const float delta = std::chrono::duration<float>(now - previous).count();
  previous = now;
  renderer->update_input(window, std::min(delta, 0.1f), !menuOpen);
  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();
  RECT bounds{};
  GetClientRect(window, &bounds);
  const UINT width = static_cast<UINT>(bounds.right);
  const UINT height = static_cast<UINT>(bounds.bottom);
  context->OMSetRenderTargets(1, &target, nullptr);
  const float backdrop[4] = {0.025f, 0.045f, 0.085f, 1.0f};
  context->ClearRenderTargetView(target, backdrop);
  renderer->render(target, width, height, delta);
  if (menuOpen) render_menu();
  ImGui::Render();
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
  swap->Present(renderer->vsync() ? 1 : 0, 0);
 }
 UnregisterHotKey(window, 1);
 UnregisterHotKey(window, 2);
 renderer->shutdown();
 renderer.reset();
 ImGui_ImplDX11_Shutdown();
 ImGui_ImplWin32_Shutdown();
 ImGui::DestroyContext();
 shutdown_d3d();
 if (IsWindow(window)) DestroyWindow(window);
 CoUninitialize();
 return 0;
}