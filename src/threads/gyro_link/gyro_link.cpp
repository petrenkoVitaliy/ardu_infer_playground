#include "gyro_link.h"
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <cstring>
#include <iostream>

namespace
{

    constexpr uint16_t MSG_ID = 220;  // custom from stm32
    constexpr uint8_t CRC_EXTRA = 42; // easter

    uint16_t crc_accumulate(uint8_t data, uint16_t crc)
    {
        uint8_t tmp = data ^ (uint8_t)(crc & 0xFF);
        tmp ^= (tmp << 4);
        return (crc >> 8) ^ ((uint16_t)tmp << 8) ^ ((uint16_t)tmp << 3) ^ ((uint16_t)tmp >> 4);
    }

    int openSerial(const std::string &port, int baud)
    {
        int fd = open(port.c_str(), O_RDWR | O_NOCTTY);
        if (fd < 0)
        {
            return -1;
        }

        termios tty{};

        tcgetattr(fd, &tty);

        tty.c_cflag = CS8 | CLOCAL | CREAD;
        tty.c_iflag = 0;
        tty.c_oflag = 0;
        tty.c_lflag = 0;
        tty.c_cc[VMIN] = 1;
        tty.c_cc[VTIME] = 0;

        cfsetispeed(&tty, B115200);
        cfsetospeed(&tty, B115200);
        tcsetattr(fd, TCSANOW, &tty);

        return fd;
    }

    bool readByte(int fd, uint8_t &b) { return read(fd, &b, 1) == 1; }

    bool readFrame(int fd, float &dx, float &dy, float &dz)
    {
        uint8_t b;

        do
        {
            if (!readByte(fd, b))
            {
                return false;
            }
        } while (b != 0xFD);

        uint8_t header[9];
        for (auto &h : header)
        {
            if (!readByte(fd, h))
            {
                return false;
            }
        }

        uint8_t length = header[0];
        uint32_t msgid = header[6] | (header[7] << 8) | (header[8] << 16);

        std::vector<uint8_t> payload(length);

        for (auto &p : payload)
        {
            if (!readByte(fd, p))
            {
                return false;
            }
        }

        uint8_t crc_lo, crc_hi;

        if (!readByte(fd, crc_lo) || !readByte(fd, crc_hi))
        {
            return false;
        }

        uint16_t crc = 0xFFFF;
        for (auto h : header)
        {
            crc = crc_accumulate(h, crc);
        }
        for (auto p : payload)
        {
            crc = crc_accumulate(p, crc);
        }

        crc = crc_accumulate(CRC_EXTRA, crc);

        uint16_t recv_crc = crc_lo | (crc_hi << 8);

        if (crc != recv_crc || msgid != MSG_ID)
        {
            return false;
        }

        int16_t dx10, dy10, dz10;

        memcpy(&dx10, &payload[0], 2);
        memcpy(&dy10, &payload[2], 2);
        memcpy(&dz10, &payload[4], 2);

        dx = dx10 / 10.0f;
        dy = dy10 / 10.0f;
        dz = dz10 / 10.0f;

        return true;
    }

}

void gyroLinkThread(SharedState &state, const std::string &port, int baud)
{
    int fd = openSerial(port, baud);

    if (fd < 0)
    {
        std::cerr << "[gyro] failed to open " << port << "\n";

        return;
    }

    while (state.running)
    {
        float dx, dy, dz;

        if (!readFrame(fd, dx, dy, dz))
        {
            std::cerr << "[gyro] skipped \n";
            continue;
        }

        std::lock_guard<std::mutex> lock(state.gyro.mtx);

        state.gyro.latest = {dx, dy, dz, std::chrono::steady_clock::now()};
        state.gyro.valid = true;
    }

    close(fd);
}