#include "pine_client.hpp"
#include <bit>
#include <array>
#include <cstring>
#include <string>
#include <vector>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
namespace kh2dm {
namespace {
bool winsock_ready() {
 static const bool ready = [] { WSADATA data{}; return WSAStartup(MAKEWORD(2, 2), &data) == 0; }();
 return ready;
}
void put32(std::uint8_t* p, std::uint32_t v) {
 for (int i=0;i<4;i++) p[i]=static_cast<std::uint8_t>((v>>(i*8))&0xff);
}
std::uint32_t get32(const std::uint8_t* p) {
 return static_cast<std::uint32_t>(p[0]) |
  (static_cast<std::uint32_t>(p[1])<<8) |
  (static_cast<std::uint32_t>(p[2])<<16) |
  (static_cast<std::uint32_t>(p[3])<<24);
}
bool send_all(SOCKET s,const std::uint8_t* data,int size) {
 int done=0; while(done<size){int n=send(s,reinterpret_cast<const char*>(data+done),size-done,0);if(n<=0)return false;done+=n;}return true;
}
bool recv_all(SOCKET s,std::uint8_t* data,int size) {
 int done=0; while(done<size){int n=recv(s,reinterpret_cast<char*>(data+done),size-done,0);if(n<=0)return false;done+=n;}return true;
}
}
PineClient::~PineClient(){disconnect();}
void PineClient::disconnect() noexcept {if(socket_!=INVALID_SOCKET){shutdown(socket_,SD_BOTH);closesocket(socket_);socket_=INVALID_SOCKET;}}
bool PineClient::connect(std::uint16_t port,std::string& error) {
 disconnect();last_error_.clear();
 if(!winsock_ready()){error="Winsock initialization failed";return false;}
 socket_=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
 if(socket_==INVALID_SOCKET){error="Could not create PINE socket";return false;}
 DWORD timeout=180;
 setsockopt(socket_,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
 setsockopt(socket_,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
 sockaddr_in endpoint{};endpoint.sin_family=AF_INET;endpoint.sin_port=htons(port);InetPtonA(AF_INET,"127.0.0.1",&endpoint.sin_addr);
 if(::connect(socket_,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint))==SOCKET_ERROR){
  error="PCSX2 PINE unavailable on 127.0.0.1:"+std::to_string(port);disconnect();return false;
 }
 std::string id;
 if(!game_id(id)){error=last_error_.empty()?"PINE handshake failed":last_error_;disconnect();return false;}
 if(id!="SLUS-21005"){error="PINE is connected to "+(id.empty()?std::string("an unknown game"):id)+", expected SLUS-21005";disconnect();return false;}
 error.clear();return true;
}
bool PineClient::transact(const std::uint8_t* request,std::size_t request_size,std::uint8_t* response,std::size_t response_size) {
 if(!connected()){last_error_="PINE is disconnected";return false;}
 if(!send_all(socket_,request,static_cast<int>(request_size))){last_error_="PINE send failed";disconnect();return false;}
 std::array<std::uint8_t,4> length_bytes{};
 if(!recv_all(socket_,length_bytes.data(),4)){last_error_="PINE response timed out or disconnected";disconnect();return false;}
 const std::uint32_t length=get32(length_bytes.data());
 if(length<5||length>1024){last_error_="Invalid PINE response length";disconnect();return false;}
 std::vector<std::uint8_t> payload(length-4);
 if(!recv_all(socket_,payload.data(),static_cast<int>(payload.size()))){last_error_="Incomplete PINE response";disconnect();return false;}
 if(payload[0]!=0){last_error_="PCSX2 rejected the PINE request (no active game VM?)";return false;}
 if(response_size>payload.size()-1){last_error_="PINE response shorter than expected";return false;}
 if(response_size)std::memcpy(response,payload.data()+1,response_size);
 return true;
}
bool PineClient::read_value(std::uint8_t opcode,std::uint32_t address,std::uint8_t* out,std::size_t size) {
 std::array<std::uint8_t,9> request{};put32(request.data(),9);request[4]=opcode;put32(request.data()+5,address);
 return transact(request.data(),request.size(),out,size);
}
bool PineClient::write_value(std::uint8_t opcode,std::uint32_t address,const std::uint8_t* value,std::size_t size) {
 std::array<std::uint8_t,13> request{};const auto total=9+size;put32(request.data(),static_cast<std::uint32_t>(total));
 request[4]=opcode;put32(request.data()+5,address);std::memcpy(request.data()+9,value,size);
 std::array<std::uint8_t,1> response{};return transact(request.data(),total,response.data(),0);
}
bool PineClient::read8(std::uint32_t a,std::uint8_t& v){return read_value(0,a,&v,1);}
bool PineClient::read16(std::uint32_t a,std::uint16_t& v){std::uint8_t b[2]{};if(!read_value(1,a,b,2))return false;v=static_cast<std::uint16_t>(b[0]|(b[1]<<8));return true;}
bool PineClient::read32(std::uint32_t a,std::uint32_t& v){std::uint8_t b[4]{};if(!read_value(2,a,b,4))return false;v=get32(b);return true;}
bool PineClient::write8(std::uint32_t a,std::uint8_t v){return write_value(4,a,&v,1);}
bool PineClient::write16(std::uint32_t a,std::uint16_t v){std::uint8_t b[2]={static_cast<std::uint8_t>(v),static_cast<std::uint8_t>(v>>8)};return write_value(5,a,b,2);}
bool PineClient::write32(std::uint32_t a,std::uint32_t v){std::uint8_t b[4];put32(b,v);return write_value(6,a,b,4);}
bool PineClient::write_float(std::uint32_t a,float v){return write32(a,std::bit_cast<std::uint32_t>(v));}
bool PineClient::game_id(std::string& id) {
 const std::uint8_t request[5]={5,0,0,0,12};
 if(!connected()){last_error_="PINE is disconnected";return false;}
 if(!send_all(socket_,request,sizeof(request))){last_error_="PINE ID request send failed";disconnect();return false;}
 std::array<std::uint8_t,4> length_bytes{};
 if(!recv_all(socket_,length_bytes.data(),4)){last_error_="PINE ID response timed out";disconnect();return false;}
 const auto length=get32(length_bytes.data());
 if(length<9||length>128){last_error_="Invalid PINE ID response length";disconnect();return false;}
 std::vector<std::uint8_t> payload(length-4);
 if(!recv_all(socket_,payload.data(),static_cast<int>(payload.size()))){last_error_="Incomplete PINE ID response";disconnect();return false;}
 if(payload[0]!=0||payload.size()<5){last_error_="PCSX2 rejected the PINE ID query";return false;}
 const auto string_size=get32(payload.data()+1);
 if(string_size==0||string_size>payload.size()-5){last_error_="Invalid PINE ID string length";return false;}
 id.assign(reinterpret_cast<const char*>(payload.data()+5),string_size-1);
 return true;
}
}
