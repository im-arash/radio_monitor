// simulator.h - generates simulated DF/spectrum packets
#pragma once

#include "packet.h"

#include <array>

// Everything the simulator needs to know to produce one packet.
struct SimParams
{
    double rxLat = 0.0;
    double rxLon = 0.0;
    double txLat = 0.0;
    double txLon = 0.0;
    double centerFreqHz = 446e6;
    double spanHz = 200e3;
    double noiseFloorDbm = -118.0;
    double txFreqHz = 446e6;
    double txBandwidthHz = 12500.0;
    double receivedDbm = -120.0;
    bool detected = false;
    bool dfMode = true;
};

class Simulator
{
public:
    Simulator();

    faraz::Packet buildPacket(const SimParams &p);

private:
    struct BgEmitter {
        double frac;
        double bwHz;
        float  levelDbm;
        int    meanOn;
        int    meanOff;
        bool   on = true;
        int    ticksLeft = 0;
        float  fadeDb = 0.f;
    };

    std::array<BgEmitter, 4> m_bg;
    double m_noiseWalk = 0.0;
};
