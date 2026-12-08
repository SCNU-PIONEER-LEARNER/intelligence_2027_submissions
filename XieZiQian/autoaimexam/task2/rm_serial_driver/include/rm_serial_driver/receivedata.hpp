#ifndef RM_SERIAL_DRIVER__RECEIVEDATA_HPP_
#define RM_SERIAL_DRIVER__RECEIVEDATA_HPP_

#include <functional>
#include <utility>
#include <vector>

#include "rm_serial_driver/packet.hpp"
#include "rm_serial_driver/rm_serial_driver.hpp"

//处理函数放在/receive
#include "rm_serial_driver/receive/bullet_speed.hpp"
#include "rm_serial_driver/receive/detect_color.hpp"
#include "rm_serial_driver/receive/gimbal_state.hpp"
#include "rm_serial_driver/receive/play_state.hpp"
#include "rm_serial_driver/receive/task_mode.hpp"
#include "rm_serial_driver/receive/tracker_command.hpp"


/*
packet.hpp每增加一个字段，在receive目录下写一个.hpp，#include一下，
然后在init_queue()里面加一行；减少一个字段，把include注释掉，
init_queue里面注释掉对应的处理函数
*/
namespace rm_serial_driver
{

//队列
class DataHandlerQueue
{
public:
  void add(std::function<void(const ReceivePacket & packet)> task)
  {
    tasks_.push_back(std::move(task));
  }

  void run(const ReceivePacket & packet)
  {
    for (size_t i = 0; i < tasks_.size(); ++i) {
      tasks_[i](packet);
    }
  }

private:
  std::vector<std::function<void(const ReceivePacket & packet)>> tasks_;
};


//防止receivedata.hpp被多个编译单元include时重复定义
inline DataHandlerQueue & getDataQueue()
{
  static DataHandlerQueue queue;
  return queue;
}

// 注册处理函数队列
inline void RMSerialDriver::init_queue()
{
  DataHandlerQueue & queue = getDataQueue();
  queue.add([this](const ReceivePacket & packet) { DetectColor(packet); });
  queue.add([this](const ReceivePacket & packet) { TrackerCommand(packet); });
  queue.add([this](const ReceivePacket & packet) { TaskMode(packet); });
  queue.add([this](const ReceivePacket & packet) { BulletSpeed(packet); });
  queue.add([this](const ReceivePacket & packet) { PlayState(packet); });
  queue.add([this](const ReceivePacket & packet) { GimbalState(packet); });
}

}

#endif
