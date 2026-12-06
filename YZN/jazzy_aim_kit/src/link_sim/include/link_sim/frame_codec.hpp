// Copyright (c) 2026 tomoon
// Licensed under the Apache-2.0 License.

#ifndef LINK_SIM__FRAME_CODEC_HPP_
#define LINK_SIM__FRAME_CODEC_HPP_

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <vector>

#include "link_sim/frame_crc.hpp"
#include "link_sim/frame.hpp"

namespace link_sim
{
static_assert(
  sizeof(link_sim::ReceivePacket) == 20,
  "ReceivePacket must stay packed and 20 bytes wide");

namespace detail
{
template<typename Packet>
inline std::vector<uint8_t> encodePacket(const Packet & packet)
{
  std::vector<uint8_t> frame(sizeof(packet));
  std::copy(
    reinterpret_cast<const uint8_t *>(&packet),
    reinterpret_cast<const uint8_t *>(&packet) + sizeof(packet), frame.begin());
  crc16::Append_CRC16_Check_Sum(frame.data(), static_cast<uint32_t>(frame.size()));
  return frame;
}
}  // namespace detail

/**
  * @brief Serialize a ReceivePacket into the on-wire frame.
  * @details The CRC16 is appended over the packed packet bytes.
  */
inline std::vector<uint8_t> encodeFrame(const link_sim::ReceivePacket & packet)
{
  return detail::encodePacket(packet);
}

/**
  * @brief Parse a raw frame into a ReceivePacket.
  * @param[in] frame : exactly sizeof(ReceivePacket) bytes.
  * @param[out] packet : parsed fields, only valid on true.
  * @return false on wrong size, wrong header or bad CRC.
  */
inline bool decodeFrame(const std::vector<uint8_t> & frame, link_sim::ReceivePacket & packet)
{
  if (frame.size() != sizeof(packet) || frame.front() != 0x5A) {
    return false;
  }
  std::copy(frame.begin(), frame.end(), reinterpret_cast<uint8_t *>(&packet));
  return crc16::Verify_CRC16_Check_Sum(frame.data(), static_cast<uint32_t>(frame.size()));
}


static_assert(
  sizeof(link_sim::SendPacket) == 29,
  "SendPacket must stay packed and 29 bytes wide");

/** Serialize a SendPacket into the 29-byte downlink frame with CRC16. */
inline std::vector<uint8_t> encodeSendFrame(const link_sim::SendPacket & packet)
{
  return detail::encodePacket(packet);
}

/**
 * Parse an upper-computer command frame. Rejects wrong size/header/CRC and
 * non-finite motion values before exposing the decoded command.
 */
inline bool decodeSendFrame(
  const std::vector<uint8_t> & frame, link_sim::SendPacket & packet)
{
  if (frame.size() != sizeof(packet) || frame.front() != 0xA5) {
    return false;
  }
  if (!crc16::Verify_CRC16_Check_Sum(frame.data(), static_cast<uint32_t>(frame.size()))) {
    return false;
  }
  std::copy(frame.begin(), frame.end(), reinterpret_cast<uint8_t *>(&packet));
  return packet.control <= 1 && packet.fire <= 1 &&
         std::isfinite(packet.yaw) && std::isfinite(packet.yaw_vel) &&
         std::isfinite(packet.yaw_acc) && std::isfinite(packet.pitch) &&
         std::isfinite(packet.pitch_vel) && std::isfinite(packet.pitch_acc);
}

}  // namespace link_sim

#endif  // LINK_SIM__FRAME_CODEC_HPP_
