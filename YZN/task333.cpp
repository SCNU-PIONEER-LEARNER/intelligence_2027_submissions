#include "RefereeParser.h"

// 1. 定义干净的数据结构（与裁判系统协议严格对齐）
#pragma pack(push, 1)
struct MatchStatus_t {
    uint8_t  game_progress;
    uint16_t stage_remain_time;
    uint64_t sync_time_stamp;
};

struct RobotHP_t {
    uint16_t hero_hp;
    uint16_t engineer_hp;
    uint16_t infantry_1_hp;
    // ...
};
#pragma pack(pop)

int main() {
    RefereeSystem::RefereeParser parser;

    // 2. 声明式注册（如果新增命令，只需在此处加代码，无需改动 RefereeParser）
    parser.bindTyped<MatchStatus_t>(
        {0x0001, 11, "比赛状态数据"}, 
        [](const MatchStatus_t& status) {
            std::cout << "[比赛状态] 进度: " << (int)status.game_progress 
                      << " 剩余时间: " << status.stage_remain_time << "s\n";
        }
    );

    parser.bindTyped<RobotHP_t>(
        {0x0003, 20, "机器人血量数据"}, 
        [](const RobotHP_t& hp) {
            std::cout << "[血量] 英雄: " << hp.hero_hp 
                      << " 工程: " << hp.engineer_hp << "\n";
        }
    );

    // 3. 模拟底层收到了一包 0x0001 的二进制数据并分发
    RefereeSystem::Payload mock_raw_data = {5, 120, 0, /*...*/}; 
    parser.dispatch(0x0001, mock_raw_data);

    return 0;
}