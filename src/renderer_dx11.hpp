#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include <string>
#include <vector>
#include <cstdint>
namespace kh2dm {
class Vfs;
class RendererDx11 {
 struct Vertex { DirectX::XMFLOAT3 position; DirectX::XMFLOAT3 normal; DirectX::XMFLOAT2 uv; };
 ID3D11Device* device_{};
 ID3D11DeviceContext* context_{};
 ID3D11VertexShader* vertex_shader_{};
 ID3D11PixelShader* pixel_shader_{};
 ID3D11VertexShader* background_vertex_shader_{};
 ID3D11PixelShader* background_pixel_shader_{};
 ID3D11Texture2D* depth_texture_{};
 ID3D11DepthStencilView* depth_view_{};
 ID3D11InputLayout* input_layout_{};
 ID3D11Buffer* constants_{};
 ID3D11Buffer* mesh_vertices_{};
 ID3D11Buffer* mesh_indices_{};
 ID3D11Buffer* grid_vertices_{};
 ID3D11Buffer* grid_indices_{};
 ID3D11Texture2D* texture_{};
 ID3D11ShaderResourceView* texture_view_{};
 ID3D11SamplerState* sampler_{};
 ID3D11RasterizerState* solid_state_{};
 ID3D11RasterizerState* wire_state_{};
 ID3D11DepthStencilState* depth_state_{};
 UINT mesh_index_count_{};
 UINT grid_index_count_{};
 float yaw_{0.7f}, pitch_{0.35f}, distance_{7.0f};
 bool wireframe_{}, vsync_{true};
 POINT last_mouse_{};
 bool dragging_{};
 float fps_{}, frame_ms_{};
 std::string texture_source_{"procedural checkerboard"};
 bool create_geometry();
 bool load_vfs_mesh(const Vfs& vfs);
 bool create_texture(const std::vector<std::uint8_t>& rgba, UINT width, UINT height);
 bool load_vfs_texture(const Vfs& vfs);
 void release_texture();
public:
 RendererDx11() = default;
 ~RendererDx11();
 RendererDx11(const RendererDx11&) = delete;
 RendererDx11& operator=(const RendererDx11&) = delete;
 bool initialize(ID3D11Device* device, ID3D11DeviceContext* context, const Vfs* vfs);
 void shutdown();
 void resize(UINT width, UINT height);
 void update_input(HWND window, float delta_seconds, bool active);
 void mouse_wheel(short delta);
 void render(ID3D11RenderTargetView* target, UINT width, UINT height, float delta_seconds);
 void reset_camera();
 void set_wireframe(bool value) noexcept { wireframe_ = value; }
 bool wireframe() const noexcept { return wireframe_; }
 void set_vsync(bool value) noexcept { vsync_ = value; }
 bool vsync() const noexcept { return vsync_; }
 float fps() const noexcept { return fps_; }
 float frame_ms() const noexcept { return frame_ms_; }
 const std::string& texture_source() const noexcept { return texture_source_; }
};
}