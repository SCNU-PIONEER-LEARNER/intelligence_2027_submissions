#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>
#include "link_sim/frame_codec.hpp"
#include "link_sim/servo_dynamics.hpp"
#include "link_sim/noise_gen.hpp"

int main() {
  using namespace link_sim;
  static_assert(sizeof(link_sim::ReceivePacket) == 20);
  static_assert(sizeof(link_sim::SendPacket) == 29);
  FrameProfile smooth; smooth.mode = DataMode::kSmooth; smooth.seed = 90;
  FrameProfile random; random.mode = DataMode::kRandom; random.seed = 90;
  for (uint64_t i = 0; i < 10000; ++i) {
    auto p = makeFrame(smooth, i);
    auto bytes = encodeFrame(p);
    assert(bytes.size() == 20 && bytes[0] == 0x5A);
    link_sim::ReceivePacket q;
    assert(decodeFrame(bytes, q));
    assert(q.detect_color <= 1 && q.task_mode <= 2 && q.reserved == 0);
    assert(std::isfinite(q.roll) && std::isfinite(q.pitch) && std::isfinite(q.yaw));
    assert(std::isfinite(q.bullet_speed));
    assert(std::fabs(q.roll) <= 0.050001 && std::fabs(q.pitch) <= 0.300001);
    assert(q.yaw >= -3.14160 && q.yaw <= 3.14160);
    assert(q.bullet_speed >= 15.0 && q.bullet_speed <= 30.0);
    auto bad = bytes; bad[5] ^= 0x01;
    assert(!decodeFrame(bad, q));
  }
  for (uint64_t i = 0; i < 10000; ++i) {
    auto p = makeFrame(random, i);
    auto bytes = encodeFrame(p);
    link_sim::ReceivePacket q;
    assert(decodeFrame(bytes, q));
    assert(q.detect_color <= 1 && q.task_mode <= 2 && q.reserved == 0);
    assert(std::fabs(q.roll) <= 0.050001 && std::fabs(q.pitch) <= 0.300001);
    assert(q.yaw >= -3.14160 && q.yaw <= 3.14160);
    assert(q.bullet_speed >= 15.0 && q.bullet_speed <= 30.0);
  }
  // Downlink command encode/decode and malformed-frame rejection.
  link_sim::SendPacket command;
  command.control = 1;
  command.fire = 1;
  command.yaw = 1.25F;
  command.yaw_vel = -0.5F;
  command.yaw_acc = 0.125F;
  command.pitch = -0.25F;
  command.pitch_vel = 0.75F;
  command.pitch_acc = -0.0625F;
  auto command_bytes = encodeSendFrame(command);
  assert(command_bytes.size() == 29 && command_bytes.front() == 0xA5);
  link_sim::SendPacket decoded_command;
  assert(decodeSendFrame(command_bytes, decoded_command));
  assert(decoded_command.control == command.control && decoded_command.fire == command.fire);
  assert(std::fabs(decoded_command.yaw - command.yaw) < 1e-6F);
  assert(std::fabs(decoded_command.yaw_vel - command.yaw_vel) < 1e-6F);
  assert(std::fabs(decoded_command.yaw_acc - command.yaw_acc) < 1e-6F);
  assert(std::fabs(decoded_command.pitch - command.pitch) < 1e-6F);
  assert(std::fabs(decoded_command.pitch_vel - command.pitch_vel) < 1e-6F);
  assert(std::fabs(decoded_command.pitch_acc - command.pitch_acc) < 1e-6F);
  auto bad_command_crc = command_bytes;
  bad_command_crc[8] ^= 0x80;
  assert(!decodeSendFrame(bad_command_crc, decoded_command));
  auto bad_command_header = command_bytes;
  bad_command_header[0] = 0x5A;
  crc16::Append_CRC16_Check_Sum(bad_command_header.data(), bad_command_header.size());
  assert(!decodeSendFrame(bad_command_header, decoded_command));
  auto short_command = command_bytes;
  short_command.pop_back();
  assert(!decodeSendFrame(short_command, decoded_command));
  auto invalid_control = command;
  invalid_control.control = 2;
  assert(!decodeSendFrame(encodeSendFrame(invalid_control), decoded_command));
  auto invalid_fire = command;
  invalid_fire.fire = 2;
  assert(!decodeSendFrame(encodeSendFrame(invalid_fire), decoded_command));
  auto non_finite = command;
  non_finite.yaw = std::numeric_limits<float>::quiet_NaN();
  assert(!decodeSendFrame(encodeSendFrame(non_finite), decoded_command));

  auto a = encodeFrame(makeFrame(smooth, 1234));
  auto b = encodeFrame(makeFrame(smooth, 1234));
  assert(a == b);
  auto wrong_header_packet = makeFrame(smooth, 1234);
  wrong_header_packet.header = 0xA5;
  auto wrong_header = encodeFrame(wrong_header_packet);
  link_sim::ReceivePacket q;
  assert(!decodeFrame(wrong_header, q));
  assert(makeSmoothFrame(smooth, 137).reset_tracker);
  assert(makeSmoothFrame(smooth, 331).change_target);
  assert(!makeSmoothFrame(smooth, 138).reset_tracker);
  assert(!makeSmoothFrame(smooth, 332).change_target);
  assert(!decodeFrame({}, q));
  auto short_frame = a; short_frame.pop_back(); assert(!decodeFrame(short_frame, q));
  auto long_frame = a; long_frame.push_back(0); assert(!decodeFrame(long_frame, q));
  // Second-order plant: bounded acceleration/velocity and convergence to setpoint.
  GimbalDynamics plant;
  plant.initialize(0.0, 0.0);
  link_sim::SendPacket setpoint{};
  setpoint.control = 1;
  setpoint.yaw = 0.8F;
  setpoint.yaw_vel = 0.0F;
  setpoint.yaw_acc = 0.0F;
  setpoint.pitch = 0.35F;
  for (int i = 0; i < 1500; ++i) {
    const auto before = plant.state();
    plant.step(&setpoint, 0.01);
    const auto after = plant.state();
    assert(std::fabs(after.yaw_velocity) <= 6.000001);
    assert(std::fabs(after.pitch_velocity) <= 4.000001);
    assert(std::fabs((after.yaw_velocity - before.yaw_velocity) / 0.01) <= 30.0001);
    assert(std::fabs((after.pitch_velocity - before.pitch_velocity) / 0.01) <= 20.0001);
    assert(after.pitch >= -1.20 && after.pitch <= 1.20);
  }
  assert(std::fabs(plant.state().yaw_error) < 0.01);
  assert(std::fabs(plant.state().pitch_error) < 0.01);
  // Loss of command brakes the simulated gimbal instead of retaining a moving setpoint.
  for (int i = 0; i < 500; ++i) plant.step(nullptr, 0.01);
  assert(std::fabs(plant.state().yaw_velocity) < 1e-6);
  assert(std::fabs(plant.state().pitch_velocity) < 1e-6);

  std::cout << "PASS: 20,000 uplink frames plus downlink command encode/decode, field roundtrip, "
               "CRC/header/size/fire/finite-value rejection, and gimbal dynamics\n";
  std::cout << "ReceivePacket=" << sizeof(link_sim::ReceivePacket)
            << " bytes, SendPacket=" << sizeof(link_sim::SendPacket) << " bytes\n";
}
