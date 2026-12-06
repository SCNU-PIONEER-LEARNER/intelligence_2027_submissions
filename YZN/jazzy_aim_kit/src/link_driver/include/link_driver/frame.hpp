// Copyright (c) 2022 ChenJun
// Licensed under the Apache-2.0 License.

#ifndef LINK_DRIVER__PACKET_HPP_
#define LINK_DRIVER__PACKET_HPP_

#include <cstdint>
#include <cstring>
#include <vector>

namespace link_driver
{
struct ReceivePacket
{
  uint8_t header = 0x5A;
  uint8_t detect_color : 1;  // 0-red 1-blue
  uint8_t task_mode : 2;     // 0-armor 1-small_buff 2-large-buff
  bool reset_tracker : 1;
  uint8_t is_play : 1;
  bool change_target : 1;
  uint8_t reserved : 2;
  float roll;
  float pitch;
  float yaw;
  float bullet_speed;
  uint16_t checksum = 0;
} __attribute__((packed));

struct SendPacket
{
  uint8_t header = 0xA5;
  uint8_t control;
  uint8_t fire;  // 0-false 1-true
  float yaw;
  float yaw_vel;
  float yaw_acc;
  float pitch;
  float pitch_vel;
  float pitch_acc;
  uint16_t checksum = 0;
} __attribute__((packed));

static_assert(sizeof(ReceivePacket) == 20, "ReceivePacket size mismatch");
static_assert(sizeof(SendPacket) == 29, "SendPacket size mismatch");

inline ReceivePacket fromBytes(const uint8_t * data, std::size_t len)
{
  ReceivePacket packet{};
  if (data != nullptr && len >= sizeof(ReceivePacket)) {
    std::memcpy(&packet, data, sizeof(ReceivePacket));
  }
  return packet;
}

inline ReceivePacket fromVector(const std::vector<uint8_t> & data)
{
  return fromBytes(data.data(), data.size());
}

inline void toBytes(const SendPacket & packet, uint8_t * out, std::size_t len)
{
  if (out != nullptr && len >= sizeof(SendPacket)) {
    std::memcpy(out, &packet, sizeof(SendPacket));
  }
}

inline std::vector<uint8_t> toVector(const SendPacket & data)
{
  std::vector<uint8_t> packet(sizeof(SendPacket));
  toBytes(data, packet.data(), packet.size());
  return packet;
}

}  // namespace link_driver

#endif  // LINK_DRIVER__PACKET_HPP_
