#include "renderer_dx11.hpp"
#include "vfs.hpp"
#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <iterator>
#include <array>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
using namespace DirectX;
namespace kh2dm {
namespace {
struct Constants { XMFLOAT4X4 world, view_projection; XMFLOAT4 light; };
constexpr char shader_source[] = R"(
cbuffer Scene : register(b0) { float4x4 world; float4x4 view_projection; float4 light; };
struct VSIn { float3 position : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
struct VSOut { float4 position : SV_POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; };
struct BGOut { float4 position : SV_POSITION; float height : TEXCOORD0; };
BGOut VSBackground(uint id : SV_VertexID) {
 BGOut o; float2 p = id == 0 ? float2(-1,1) : (id == 1 ? float2(3,1) : float2(-1,-3));
 o.position = float4(p,0.999,1); o.height = p.y; return o;
}
float4 PSBackground(BGOut input) : SV_TARGET {
 float t = saturate((input.height + 1.0) * 0.5);
 return float4(lerp(float3(0.012,0.02,0.045),float3(0.16,0.25,0.36),t),1);
}
VSOut VSMain(VSIn input) {
 VSOut output;
 float4 wp = mul(float4(input.position, 1.0), world);
 output.position = mul(wp, view_projection);
 output.normal = normalize(mul(float4(input.normal, 0.0), world).xyz);
 output.uv = input.uv;
 return output;
}
Texture2D albedo : register(t0);
SamplerState linear_sampler : register(s0);
float4 PSMain(VSOut input) : SV_TARGET {
 float3 n = normalize(input.normal);
 float diffuse = saturate(dot(n, normalize(-light.xyz))) * 0.78 + 0.22;
 float4 texel = albedo.Sample(linear_sampler, input.uv);
 return float4(texel.rgb * diffuse, texel.a);
})";
template<class T> void release(T*& p) { if (p) { p->Release(); p = nullptr; } }
}
RendererDx11::~RendererDx11() { shutdown(); }
bool RendererDx11::initialize(ID3D11Device* device, ID3D11DeviceContext* context, const Vfs* vfs) {
 shutdown();
 if (!device || !context) return false;
 device_ = device; device_->AddRef();
 context_ = context; context_->AddRef();
 ComPtr<ID3DBlob> vs, ps, bg_vs, bg_ps, errors;
 HRESULT hr = D3DCompile(shader_source, sizeof(shader_source)-1, "kh2dm_scene.hlsl", nullptr, nullptr, "VSMain", "vs_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &vs, &errors);
 if (FAILED(hr)) return false;
 hr = D3DCompile(shader_source, sizeof(shader_source)-1, "kh2dm_scene.hlsl", nullptr, nullptr, "PSMain", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &ps, &errors);
 if (FAILED(hr)) return false;
 if (FAILED(D3DCompile(shader_source, sizeof(shader_source)-1, "kh2dm_scene.hlsl", nullptr, nullptr, "VSBackground", "vs_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &bg_vs, &errors))) return false;
 if (FAILED(D3DCompile(shader_source, sizeof(shader_source)-1, "kh2dm_scene.hlsl", nullptr, nullptr, "PSBackground", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &bg_ps, &errors))) return false;
 if (FAILED(device_->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertex_shader_))) return false;
 if (FAILED(device_->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &pixel_shader_))) return false;
 if (FAILED(device_->CreateVertexShader(bg_vs->GetBufferPointer(), bg_vs->GetBufferSize(), nullptr, &background_vertex_shader_))) return false;
 if (FAILED(device_->CreatePixelShader(bg_ps->GetBufferPointer(), bg_ps->GetBufferSize(), nullptr, &background_pixel_shader_))) return false;
 const D3D11_INPUT_ELEMENT_DESC layout[] = {
  {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
  {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
  {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}
 };
 if (FAILED(device_->CreateInputLayout(layout,3,vs->GetBufferPointer(),vs->GetBufferSize(),&input_layout_))) return false;
 D3D11_BUFFER_DESC cb{}; cb.ByteWidth=sizeof(Constants); cb.Usage=D3D11_USAGE_DEFAULT; cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
 if (FAILED(device_->CreateBuffer(&cb,nullptr,&constants_))) return false;
 D3D11_SAMPLER_DESC sd{}; sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP; sd.MaxLOD=D3D11_FLOAT32_MAX;
 if (FAILED(device_->CreateSamplerState(&sd,&sampler_))) return false;
 D3D11_RASTERIZER_DESC rd{}; rd.FillMode=D3D11_FILL_SOLID; rd.CullMode=D3D11_CULL_BACK; rd.DepthClipEnable=TRUE;
 if (FAILED(device_->CreateRasterizerState(&rd,&solid_state_))) return false;
 rd.FillMode=D3D11_FILL_WIREFRAME;
 if (FAILED(device_->CreateRasterizerState(&rd,&wire_state_))) return false;
 D3D11_DEPTH_STENCIL_DESC dd{}; dd.DepthEnable=TRUE; dd.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc=D3D11_COMPARISON_LESS;
 if (FAILED(device_->CreateDepthStencilState(&dd,&depth_state_))) return false;
 if (!create_geometry()) return false;
 std::vector<std::uint8_t> checker(64*64*4);
 for (UINT y=0;y<64;y++) for (UINT x=0;x<64;x++) {
  const bool light=((x/8)^(y/8))&1; const size_t p=(y*64+x)*4;
  checker[p]=light?190:55; checker[p+1]=light?145:75; checker[p+2]=light?95:125; checker[p+3]=255;
 }
 if (!create_texture(checker,64,64)) return false;
 if (vfs) { load_vfs_mesh(*vfs); load_vfs_texture(*vfs); }
 return true;
}
bool RendererDx11::create_geometry() {
 const Vertex cube[] = {
  {{-1,-1,-1},{0,0,-1},{0,1}},{{-1,1,-1},{0,0,-1},{0,0}},{{1,1,-1},{0,0,-1},{1,0}},{{1,-1,-1},{0,0,-1},{1,1}},
  {{-1,-1,1},{0,0,1},{0,1}},{{1,-1,1},{0,0,1},{1,1}},{{1,1,1},{0,0,1},{1,0}},{{-1,1,1},{0,0,1},{0,0}},
  {{-1,-1,-1},{-1,0,0},{0,1}},{{-1,-1,1},{-1,0,0},{1,1}},{{-1,1,1},{-1,0,0},{1,0}},{{-1,1,-1},{-1,0,0},{0,0}},
  {{1,-1,-1},{1,0,0},{0,1}},{{1,1,-1},{1,0,0},{0,0}},{{1,1,1},{1,0,0},{1,0}},{{1,-1,1},{1,0,0},{1,1}},
  {{-1,-1,-1},{0,-1,0},{0,1}},{{1,-1,-1},{0,-1,0},{1,1}},{{1,-1,1},{0,-1,0},{1,0}},{{-1,-1,1},{0,-1,0},{0,0}},
  {{-1,1,-1},{0,1,0},{0,1}},{{-1,1,1},{0,1,0},{0,0}},{{1,1,1},{0,1,0},{1,0}},{{1,1,-1},{0,1,0},{1,1}}
 };
 const UINT indices[] = {0,1,2,0,2,3,4,5,6,4,6,7,8,9,10,8,10,11,12,13,14,12,14,15,16,17,18,16,18,19,20,21,22,20,22,23};
 D3D11_BUFFER_DESC bd{}; D3D11_SUBRESOURCE_DATA init{}; bd.Usage=D3D11_USAGE_DEFAULT; bd.BindFlags=D3D11_BIND_VERTEX_BUFFER; bd.ByteWidth=sizeof(cube); init.pSysMem=cube;
 if (FAILED(device_->CreateBuffer(&bd,&init,&mesh_vertices_))) return false;
 bd.BindFlags=D3D11_BIND_INDEX_BUFFER; bd.ByteWidth=sizeof(indices); init.pSysMem=indices;
 if (FAILED(device_->CreateBuffer(&bd,&init,&mesh_indices_))) return false; mesh_index_count_=static_cast<UINT>(std::size(indices));
 std::vector<Vertex> grid; std::vector<UINT> gi;
 for (int i=-10;i<=10;i++) {
  const float p=static_cast<float>(i);
  const XMFLOAT3 colorNormal{0,1,0};
  grid.push_back({{-10, -1.05f, p},colorNormal,{0,0}}); grid.push_back({{10,-1.05f,p},colorNormal,{1,0}});
  grid.push_back({{p,-1.05f,-10},colorNormal,{0,0}}); grid.push_back({{p,-1.05f,10},colorNormal,{1,0}});
 }
 for (UINT i=0;i<grid.size();i++) gi.push_back(i);
 bd={}; init={}; bd.Usage=D3D11_USAGE_DEFAULT; bd.BindFlags=D3D11_BIND_VERTEX_BUFFER; bd.ByteWidth=static_cast<UINT>(grid.size()*sizeof(Vertex)); init.pSysMem=grid.data();
 if (FAILED(device_->CreateBuffer(&bd,&init,&grid_vertices_))) return false;
 bd.BindFlags=D3D11_BIND_INDEX_BUFFER; bd.ByteWidth=static_cast<UINT>(gi.size()*sizeof(UINT)); init.pSysMem=gi.data();
 if (FAILED(device_->CreateBuffer(&bd,&init,&grid_indices_))) return false; grid_index_count_=static_cast<UINT>(gi.size());
 return true;
}
void RendererDx11::release_texture() { release(texture_view_); release(texture_); }
bool RendererDx11::load_vfs_mesh(const Vfs& vfs) {
 auto file=vfs.read_file("viewport.obj",8u*1024u*1024u);
 if (!file) return false;
 std::string source(file->first.begin(),file->first.end());
 std::vector<XMFLOAT3> positions,normals;
 std::vector<XMFLOAT2> uvs;
 std::vector<Vertex> vertices;
 std::vector<UINT> indices;
 auto index_of=[](int value,std::size_t count)->std::size_t {
  if (value>0) return static_cast<std::size_t>(value-1);
  if (value<0) return count-static_cast<std::size_t>(-value);
  return count;
 };
 std::istringstream input(source);
 std::string line;
 while (std::getline(input,line)) {
  std::istringstream row(line);
  std::string kind;
  row>>kind;
  if (kind=="v") {
   XMFLOAT3 value{}; if (row>>value.x>>value.y>>value.z) positions.push_back(value);
  } else if (kind=="vn") {
   XMFLOAT3 value{}; if (row>>value.x>>value.y>>value.z) normals.push_back(value);
  } else if (kind=="vt") {
   XMFLOAT2 value{}; if (row>>value.x>>value.y) uvs.push_back(value);
  } else if (kind=="f") {
   std::vector<Vertex> face;
   std::string token;
   while (row>>token) {
    std::istringstream fields(token);
    std::string p,t,n;
    std::getline(fields,p,'/'); std::getline(fields,t,'/'); std::getline(fields,n,'/');
    try {
     const auto pi=index_of(std::stoi(p),positions.size());
     const auto ti=t.empty()?uvs.size():index_of(std::stoi(t),uvs.size());
     const auto ni=n.empty()?normals.size():index_of(std::stoi(n),normals.size());
     if (pi>=positions.size() || (!t.empty()&&ti>=uvs.size()) || (!n.empty()&&ni>=normals.size())) return false;
     const XMFLOAT3 normal=n.empty()?XMFLOAT3{0,1,0}:normals[ni];
     const XMFLOAT2 uv=t.empty()?XMFLOAT2{0,0}:uvs[ti];
     face.push_back({positions[pi],normal,uv});
    } catch (...) { return false; }
   }
   for (std::size_t i=1;i+1<face.size();++i) {
    if (vertices.size()>300000) return false;
    indices.push_back(static_cast<UINT>(vertices.size())); vertices.push_back(face[0]);
    indices.push_back(static_cast<UINT>(vertices.size())); vertices.push_back(face[i]);
    indices.push_back(static_cast<UINT>(vertices.size())); vertices.push_back(face[i+1]);
   }
  }
 }
 if (vertices.empty() || indices.empty()) return false;
 D3D11_BUFFER_DESC desc{}; D3D11_SUBRESOURCE_DATA data{};
 desc.Usage=D3D11_USAGE_DEFAULT; desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
 desc.ByteWidth=static_cast<UINT>(vertices.size()*sizeof(Vertex)); data.pSysMem=vertices.data();
 ID3D11Buffer* new_vertices=nullptr;
 if (FAILED(device_->CreateBuffer(&desc,&data,&new_vertices))) return false;
 desc.BindFlags=D3D11_BIND_INDEX_BUFFER; desc.ByteWidth=static_cast<UINT>(indices.size()*sizeof(UINT)); data.pSysMem=indices.data();
 ID3D11Buffer* new_indices=nullptr;
 if (FAILED(device_->CreateBuffer(&desc,&data,&new_indices))) { new_vertices->Release(); return false; }
 release(mesh_vertices_); release(mesh_indices_);
 mesh_vertices_=new_vertices; mesh_indices_=new_indices; mesh_index_count_=static_cast<UINT>(indices.size());
 return true;
}
bool RendererDx11::create_texture(const std::vector<std::uint8_t>& rgba, UINT width, UINT height) {
 if (rgba.size()!=static_cast<size_t>(width)*height*4 || !width || !height) return false;
 release_texture(); D3D11_TEXTURE2D_DESC td{}; td.Width=width; td.Height=height; td.MipLevels=1; td.ArraySize=1; td.Format=DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count=1; td.Usage=D3D11_USAGE_DEFAULT; td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=rgba.data(); data.SysMemPitch=width*4;
 if (FAILED(device_->CreateTexture2D(&td,&data,&texture_))) return false;
 if (FAILED(device_->CreateShaderResourceView(texture_,nullptr,&texture_view_))) return false;
 return true;
}
bool RendererDx11::load_vfs_texture(const Vfs& vfs) {
 for (const char* path : {"viewport.png","viewport.jpg","viewport.bmp"}) {
  auto bytes=vfs.read_file(path,16u*1024u*1024u); if (!bytes) continue;
  ComPtr<IWICImagingFactory> factory; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))) break;
  ComPtr<IWICStream> stream; if (FAILED(factory->CreateStream(&stream))) break;
  if (FAILED(stream->InitializeFromMemory(bytes->first.data(),static_cast<DWORD>(bytes->first.size())))) continue;
  ComPtr<IWICBitmapDecoder> decoder; if (FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder))) continue;
  ComPtr<IWICBitmapFrameDecode> frame; if (FAILED(decoder->GetFrame(0,&frame))) continue;
  ComPtr<IWICFormatConverter> converter; if (FAILED(factory->CreateFormatConverter(&converter))) continue;
  if (FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) continue;
  UINT w=0,h=0; if (FAILED(converter->GetSize(&w,&h)) || !w || !h || uint64_t(w)*h>16u*1024u*1024u) continue;
  std::vector<std::uint8_t> rgba(static_cast<size_t>(w)*h*4);
  if (FAILED(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(rgba.size()),rgba.data()))) continue;
  if (create_texture(rgba,w,h)) { texture_source_=bytes->second; return true; }
 }
 return false;
}
void RendererDx11::resize(UINT width, UINT height) {
 release(depth_view_); release(depth_texture_);
 if (!device_ || !width || !height) return;
 D3D11_TEXTURE2D_DESC desc{}; desc.Width=width; desc.Height=height; desc.MipLevels=1; desc.ArraySize=1; desc.Format=DXGI_FORMAT_D24_UNORM_S8_UINT; desc.SampleDesc.Count=1; desc.Usage=D3D11_USAGE_DEFAULT; desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
 if (SUCCEEDED(device_->CreateTexture2D(&desc,nullptr,&depth_texture_))) device_->CreateDepthStencilView(depth_texture_,nullptr,&depth_view_);
}
void RendererDx11::reset_camera() { yaw_=0.7f; pitch_=0.35f; distance_=7.0f; dragging_=false; }
void RendererDx11::mouse_wheel(short delta) { distance_=std::clamp(distance_-static_cast<float>(delta)/120.0f*0.7f,2.0f,30.0f); }
void RendererDx11::update_input(HWND window,float dt,bool active) {
 if (!active) { dragging_=false; return; }
 POINT p{}; GetCursorPos(&p); ScreenToClient(window,&p);
 if (GetAsyncKeyState(VK_RBUTTON)&0x8000) {
  if (dragging_) { yaw_+=static_cast<float>(p.x-last_mouse_.x)*0.008f; pitch_=std::clamp(pitch_+static_cast<float>(p.y-last_mouse_.y)*0.008f,-1.45f,1.45f); }
  dragging_=true; last_mouse_=p;
 } else dragging_=false;
 const float speed=dt*3.0f;
 if (GetAsyncKeyState('A')&0x8000) yaw_-=speed;
 if (GetAsyncKeyState('D')&0x8000) yaw_+=speed;
 if (GetAsyncKeyState('W')&0x8000) pitch_=std::clamp(pitch_+speed,-1.45f,1.45f);
 if (GetAsyncKeyState('S')&0x8000) pitch_=std::clamp(pitch_-speed,-1.45f,1.45f);
 if (GetAsyncKeyState('Q')&0x8000) distance_=std::clamp(distance_-speed*2,2.0f,30.0f);
 if (GetAsyncKeyState('E')&0x8000) distance_=std::clamp(distance_+speed*2,2.0f,30.0f);
 if ((GetAsyncKeyState('R')&1)!=0) reset_camera();
}
void RendererDx11::render(ID3D11RenderTargetView* target,UINT width,UINT height,float dt) {
 if (!device_||!context_||!target||!width||!height) return;
 context_->OMSetRenderTargets(1,&target,depth_view_);
 context_->ClearDepthStencilView(depth_view_,D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1.0f,0);
 context_->IASetInputLayout(nullptr); context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 context_->VSSetShader(background_vertex_shader_,nullptr,0); context_->PSSetShader(background_pixel_shader_,nullptr,0);
 context_->OMSetDepthStencilState(nullptr,0); context_->Draw(3,0);
 frame_ms_=dt*1000.0f; fps_=dt>0?1.0f/dt:0.0f;
 const float aspect=static_cast<float>(width)/static_cast<float>(height);
 XMVECTOR eye=XMVectorSet(distance_*std::cos(pitch_)*std::sin(yaw_),distance_*std::sin(pitch_),distance_*std::cos(pitch_)*std::cos(yaw_),1);
 XMMATRIX view=XMMatrixLookAtLH(eye,XMVectorZero(),XMVectorSet(0,1,0,0));
 XMMATRIX projection=XMMatrixPerspectiveFovLH(XM_PIDIV4,aspect,0.1f,100.0f);
 XMMATRIX vp=XMMatrixMultiply(view,projection);
 Constants constants{}; XMStoreFloat4x4(&constants.world,XMMatrixTranspose(XMMatrixIdentity())); XMStoreFloat4x4(&constants.view_projection,XMMatrixTranspose(vp)); constants.light={-0.4f,-1.0f,-0.3f,0};
 context_->UpdateSubresource(constants_,0,nullptr,&constants,0,0);
 context_->IASetInputLayout(input_layout_); context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST); context_->OMSetDepthStencilState(depth_state_,0);
 context_->VSSetShader(vertex_shader_,nullptr,0); context_->PSSetShader(pixel_shader_,nullptr,0); context_->VSSetConstantBuffers(0,1,&constants_); context_->PSSetConstantBuffers(0,1,&constants_);
 context_->PSSetShaderResources(0,1,&texture_view_); context_->PSSetSamplers(0,1,&sampler_); context_->OMSetDepthStencilState(depth_state_,0);
 const UINT stride=sizeof(Vertex),offset=0; ID3D11Buffer* vb=grid_vertices_; context_->IASetVertexBuffers(0,1,&vb,&stride,&offset); context_->IASetIndexBuffer(grid_indices_,DXGI_FORMAT_R32_UINT,0); context_->RSSetState(solid_state_); context_->DrawIndexed(grid_index_count_,0,0);
 vb=mesh_vertices_; context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); context_->IASetVertexBuffers(0,1,&vb,&stride,&offset); context_->IASetIndexBuffer(mesh_indices_,DXGI_FORMAT_R32_UINT,0); context_->RSSetState(wireframe_?wire_state_:solid_state_); context_->DrawIndexed(mesh_index_count_,0,0);
 ID3D11ShaderResourceView* null_view=nullptr; context_->PSSetShaderResources(0,1,&null_view); context_->RSSetState(nullptr);
}
void RendererDx11::shutdown() {
 release_texture(); release(vertex_shader_); release(pixel_shader_); release(background_vertex_shader_); release(background_pixel_shader_); release(input_layout_);
 release(constants_); release(mesh_vertices_); release(mesh_indices_);
 release(grid_vertices_); release(grid_indices_); release(sampler_);
 release(solid_state_); release(wire_state_); release(depth_state_); release(depth_view_); release(depth_texture_);
 if (context_) { context_->Release(); context_=nullptr; } if (device_) { device_->Release(); device_=nullptr; }
}
}