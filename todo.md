docker run --rm -it --net=host -e DISPLAY=$DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix:rw --device /dev/dri --security-opt label=disable gazebo-ardupilot bash

gz sim -v4 -r iris_runway.sdf
GST_DEBUG=3 gz sim -v4 -r iris_runway.sdf

//
docker run --rm -it --net=host -v $PWD:/ardupilot:Z ardupilot-dev bash
export PATH=$PATH:/ardupilot/Tools/autotest
cd /ardupilot/ArduCopter
sim_vehicle.py -v ArduCopter -f gazebo-iris --model JSON -w --console

//
./build/mavsdk_test1
