# mavsdk_inference

**[WIP]**

A multi-threaded C++ application that closes the loop between perception and flight control for ArduPilot/Gazebo SITL:
a Gazebo camera feed is streamed over a custom TCP relay,
run through YOLOv8n (ONNX Runtime) with NMS and a custom IoU-based tracker, and converted into MAVSDK Offboard flight commands.

## Architecture

```
Gazebo (SITL sim)
   │  camera topic (gz-transport)
   ▼
gazebo/relay/relay.cpp   — subscribes to the Gazebo camera topic, JPEG-encodes
   │                        frames, serves them over a raw TCP socket (:6000)
   │  TCP (length-prefixed JPEG frames)
   ▼
pilot_app_tui (src/)
   ├── vision.cpp     — receives frames, runs YOLOv8n via ONNX Runtime,
   │                     applies NMS, feeds detections to the tracker,
   │                     publishes tracks into SharedState
   ├── tracker.cpp     — IOUTracker: IoU matching + track aging
   ├── commands.cpp    — interactive stdin command interface (operator input)
   ├── task.cpp        — task state (SEARCH / GOTO / ORBIT_TARGET / CUSTOM_CIRCLE)
   ├── control.cpp     — control loop: converts the current task + tracked
   │                     targets into MAVSDK Offboard position/yaw setpoints
   ├── shared_state.h  — mutex-protected task & target state shared across threads
   └── main.cpp        — connects to MAVSDK, arms/takes off, starts the
   │                     vision/command threads and the control loop
   │  MAVLink (MAVSDK Offboard, udpin://0.0.0.0:14550)
   ▼
ArduPilot SITL ── flight control
```

Three concurrent threads (vision, command, control), coordinated through a mutex & `SharedState` (current task + tracked targets) and an atomic `running` flag.

## Flight Behaviors

Selectable at runtime via the command interface (`commands.cpp`):

| Command               | Behavior                                                                  |
| --------------------- | ------------------------------------------------------------------------- |
| `circle <radius>`     | Orbit a custom circle of the given radius around the current position     |
| `goto <north> <east>` | Fly directly to a point, then auto-transition back to `SEARCH` on arrival |
| `focus <id>`          | Lock onto a specific tracked object ID and continuously orbit it          |
| `status`              | Print the current task state                                              |
| `quit` / `exit`       | Stop the control loop and land                                            |

`SEARCH`/`CUSTOM_CIRCLE` and `ORBIT_TARGET` share the same orbiting math but differ deliberately in yaw: while searching, the drone faces its direction of travel around the circle (to scan); while orbiting a locked target, it continuously faces the target's estimated position (to keep it in frame). If the tracked target is lost, the loop stops the drone (`set_velocity_body({0,0,0,0})`) rather than continuing blind.

## Simulation Environment

`docker-compose.yml` defines two services:

- **`sitl`** — built directly from the official [ArduPilot/ardupilot](https://github.com/ArduPilot/ardupilot) Dockerfile. `sitl/entrypoint.sh` clones ArduPilot on first run, sets up a Python venv with the required SITL tooling, and launches `sim_vehicle.py -v ArduCopter -f gazebo-iris --model JSON`. Named volumes persist the ArduPilot source tree and `ccache` between runs.
- **`gazebo`** — built from `gazebo/Dockerfile` (Ubuntu 24.04 + `gz-harmonic` + [ArduPilot/ardupilot_gazebo](https://github.com/ArduPilot/ardupilot_gazebo) plugin, built from source). `gazebo/start.sh` builds the `relay` binary if needed, launches the `baylands_drone.sdf` world, waits for the camera topic to appear, then runs the relay.

## Running

```bash
docker compose up

./build/pilot_app_tui
```
