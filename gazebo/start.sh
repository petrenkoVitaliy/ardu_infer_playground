#!/bin/bash
set -e

if [ ! -f /workspace/relay/build/relay ]; then
    echo "-----> Build relay"
    cmake -B /workspace/relay/build -S /workspace/relay
    cmake --build /workspace/relay/build
fi

cd /gz_ws/ardupilot_gazebo/worlds
gz sim -v4 -r /workspace/worlds/baylands_drone.sdf &
GZ_PID=$!

echo "-----> Waitin for camera"
CAMERA_TOPIC="/world/iris_runway/model/iris_with_gimbal/model/gimbal/link/pitch_link/sensor/camera/image"
until gz topic -l 2>/dev/null | grep -q "$CAMERA_TOPIC"; do
    sleep 1
done
echo "-----> Launching..."

/workspace/relay/build/relay

kill $GZ_PID 2>/dev/null || true
wait $GZ_PID 2>/dev/null || true