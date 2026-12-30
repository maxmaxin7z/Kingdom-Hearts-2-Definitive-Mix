#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <winsock2.h>
namespace kh2dm {
class PineClient {
public:
 PineClient() = default;
 ~PineClient();
 PineClient(const PineClient&) = delete;
 PineClient& operator=(const PineClient&) = delete;
 bool connect(std::uint16_t port, std::string& error);
 void disconnect() noexcept;
 bool connected() const noexcept { return socket_ != INVALID_SOCKET; }
 bool read8(std::uint32_t address, std::uint8_t& value);
 bool read16(std::uint32_t address, std::uint16_t& value);
 bool read32(std::uint32_t address, std::uint32_t& value);
 bool write8(std::uint32_t address, std::uint8_t value);
 bool write16(std::uint32_t address, std::uint16_t value);
 bool write32(std::uint32_t address, std::uint32_t value);
 bool write_float(std::uint32_t address, float value);
 bool game_id(std::string& id);
 const std::string& last_error() const noexcept { return last_error_; }
private:
 SOCKET socket_{INVALID_SOCKET};
 std::string last_error_;
 bool transact(const std::uint8_t* request, std::size_t request_size,
               std::uint8_t* response, std::size_t response_size);
 bool read_value(std::uint8_t opcode, std::uint32_t address, std::uint8_t* out, std::size_t size);
 bool write_value(std::uint8_t opcode, std::uint32_t address, const std::uint8_t* value, std::size_t size);
};
}
