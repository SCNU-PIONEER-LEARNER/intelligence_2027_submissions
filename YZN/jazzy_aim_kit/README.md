# jazzy_aim_kit

ROS 2 **Jazzy** / Ubuntu **24.04** gimbal-link toolkit:

| Package | Role |
|---------|------|
| `aim_iface` | Message definitions |
| `aim_util` | Math, EKF, PnP, ballistics helpers |
| `link_driver` | Host serial (or virtual) link node |
| `link_sim` | Software board simulator |

## Build

```bash
# Ubuntu 24.04 with ROS 2 Jazzy installed
source /opt/ros/jazzy/setup.bash
cd /path/to/parent
# this folder is already a colcon workspace root (contains src/)
rosdep install --from-paths src -y --ignore-src
colcon build --symlink-install
source install/setup.bash
```

Or:

```bash
./scripts/build.sh
```

## Run (virtual board, no hardware)

```bash
source install/setup.bash
ros2 run link_sim link_sim_node &
ros2 launch link_driver link_driver.launch.py use_virtual_low_board:=true
```

## Run (real serial)

```bash
ros2 launch link_driver link_driver.launch.py device_name:=/dev/ttyACM0
```

## Notes

- Target platform: Ubuntu 24.04 LTS + ROS 2 Jazzy only.
- Protocol frames stay binary-compatible with the previous stack; package/file names are new.
