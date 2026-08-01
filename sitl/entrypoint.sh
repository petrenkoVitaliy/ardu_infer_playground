#!/bin/bash
set -e

if [ ! -d /ardupilot/.git ]; then
    echo "----> Clonning ArduPilot"
    rm -rf /ardupilot/* /ardupilot/.[!.]* 2>/dev/null || true
    git clone --recurse-submodules https://github.com/ArduPilot/ardupilot.git /ardupilot
fi

if [ ! -f /ardupilot/.venv/bin/pexpect ]; then
    python3 -m venv /ardupilot/.venv
    /ardupilot/.venv/bin/pip install --upgrade pip
    /ardupilot/.venv/bin/pip install \
        pymavlink MAVProxy kconfiglib jinja2 empy==3.3.4 jsonschema \
        pyros-genmsg packaging toml numpy future lxml pyserial \
        geocoder ptyprocess dronecan flake8 junitparser pygame \
        intelhex pexpect
fi
export PATH="/ardupilot/.venv/bin:$PATH"

export PATH=$PATH:/ardupilot/Tools/autotest
cd /ardupilot/ArduCopter

exec sim_vehicle.py -v ArduCopter -f gazebo-iris --model JSON --console