#pragma once
#include <cstddef>
#include <cstdint>
namespace neptune::local_validation {
std::uint8_t ipv4(const char16_t*); // B53F0
std::uint8_t port(const char16_t*); // B5610
std::uint8_t hostname(const char16_t*); // B56D8, also accepts IPv4
std::uint8_t parse_endpoint(const char16_t*,char16_t*,std::size_t,char16_t*,std::size_t); // B4EA0
std::uint8_t endpoint(const char16_t*); // B56A8
std::uint8_t parse_resolution(const char16_t*,std::uint16_t*,std::uint16_t*); // B57A8
std::uint8_t resolution(const char16_t*); // B579C
std::uint8_t uuid(const char16_t*); // B5888: original accepts any value
}
