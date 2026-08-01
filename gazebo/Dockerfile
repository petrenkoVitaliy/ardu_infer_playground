FROM ubuntu:24.04

RUN apt-get update && apt-get install -y curl lsb-release gnupg wget git cmake build-essential

RUN curl https://packages.osrfoundation.org/gazebo.gpg --output /usr/share/keyrings/pkgs-osrf-archive-keyring.gpg && \
    echo "deb [arch=$(dpkg --print-architecture) signed-by=/usr/share/keyrings/pkgs-osrf-archive-keyring.gpg] https://packages.osrfoundation.org/gazebo/ubuntu-stable $(lsb_release -cs) main" \
    | tee /etc/apt/sources.list.d/gazebo-stable.list

RUN apt-get update && apt-get install -y gz-harmonic libgz-sim8-dev rapidjson-dev \
    libopencv-dev gz-tools2 \
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev
    
WORKDIR /gz_ws
RUN git clone https://github.com/ArduPilot/ardupilot_gazebo.git
RUN cd ardupilot_gazebo && mkdir build && cd build && \
    GZ_VERSION=harmonic cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo && \
    make -j$(nproc)

ENV GZ_SIM_SYSTEM_PLUGIN_PATH=/gz_ws/ardupilot_gazebo/build:$GZ_SIM_SYSTEM_PLUGIN_PATH
ENV GZ_SIM_RESOURCE_PATH=/gz_ws/ardupilot_gazebo/models:/gz_ws/ardupilot_gazebo/worlds:$GZ_SIM_RESOURCE_PATH

WORKDIR /gz_ws/ardupilot_gazebo/worlds
COPY start.sh /workspace/start.sh
RUN chmod +x /workspace/start.sh

CMD ["/workspace/start.sh"]