#ifndef RM_SERIAL_DRIVER__RECEIVE__TRACKER_COMMAND_HPP_
#define RM_SERIAL_DRIVER__RECEIVE__TRACKER_COMMAND_HPP_

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

namespace rm_serial_driver
{
inline void RMSerialDriver::TrackerCommand(const ReceivePacket & packet)
{
  if (packet.reset_tracker) {
    resetTracker();
  }

  if (packet.change_target) {
    changeTarget();
  }
}

}

#endif
