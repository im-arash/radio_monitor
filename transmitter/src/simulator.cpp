// simulator.cpp
#include "simulator.h"

#include <QDateTime>
#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
constexpr double kDeg2Rad = 0.01745329251994329577;
constexpr double kRad2Deg = 57.2957795130823208768;
constexpr double kTwoPi = 6.283185307179586;
constexpr int kDefaultBins = 256;

double computeBearingDeg(double lat1, double lon1, double lat2, double lon2)
{
    const double phi1 = lat1 * kDeg2Rad;
    const double phi2 = lat2 * kDeg2Rad;
    const double dLambda = (lon2 - lon1) * kDeg2Rad;

    const double y = std::sin(dLambda) * std::cos(phi2);
    const double x = std::cos(phi1) * std::sin(phi2)
                     - std::sin(phi1) * std::cos(phi2) * std::cos(dLambda);
    double brg = std::atan2(y, x) * kRad2Deg;
    if (brg < 0.0) {
        brg += 360.0;
    }
    return brg;
}

// Standard normal (Box-Muller)
double gauss(QRandomGenerator *r)
{
    const double u1 = 1.0 - r->generateDouble();   // (0,1]
    const double u2 = r->generateDouble();
    return std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
}
} // namespace

Simulator::Simulator()
{
    // A handful of narrow emitters with real gaps of noise floor between them.
    // Levels are 20-40 dB above a -118 dBm floor, so nothing saturates the waterfall.
    m_bg = {{
        //  frac   bwHz   level  on  off
        { -0.38, 12500.0, -82.f,  0,  0 },   // continuous, medium
        { -0.14, 10000.0, -105.f, 12, 45 },   // bursty, weak
        {  0.22, 6500.0, -110.f, 10, 35 },   // bursty, medium
        {  0.40,  8000.0, -115.f,  0,  0 },   // continuous, weak
    }};
    for (auto &e : m_bg) {
        e.ticksLeft = 1 + static_cast<int>(QRandomGenerator::global()->bounded(40));
    }
}

faraz::Packet Simulator::buildPacket(const SimParams &p)
{
    faraz::Packet pkt{};
    pkt.magic = faraz::kPacketMagic;
    pkt.version = faraz::kPacketVersion;
    pkt.timestampMs = static_cast<quint64>(QDateTime::currentMSecsSinceEpoch());

    pkt.longitude = p.rxLon;
    pkt.latitude = p.rxLat;
    pkt.flags |= faraz::PacketFlagHasCoord;

    pkt.centerFrequencyHz = p.centerFreqHz;
    pkt.spanHz = p.spanHz;

    if (p.dfMode) {
        pkt.flags |= faraz::PacketFlagDfMode;
    }

    auto *rng = QRandomGenerator::global();

    const bool hasValidTx = std::isfinite(p.txLat) && std::isfinite(p.txLon)
                            && std::isfinite(p.receivedDbm);

    // Fast fading of the main link
    const float fadeDb = static_cast<float>(gauss(rng) * 0.8);

    // ---- Bearing: noise grows as SNR drops, plus rare multipath outliers ----
    // (change to `hasValidTx && p.detected` if you don't want bearings for an undetected TX)
    if (hasValidTx) {
        double brg = computeBearingDeg(p.rxLat, p.rxLon, p.txLat, p.txLon);

        const double snr = p.receivedDbm - p.noiseFloorDbm;
        const double sigma = std::clamp(14.0 - 0.35 * snr, 2.5, 12.0);   // degrees
        brg += gauss(rng) * sigma;

        if (rng->generateDouble() < 0.06) {                              // multipath hit
            const double sign = (rng->generateDouble() < 0.5) ? -1.0 : 1.0;
            brg += sign * (25.0 + 60.0 * rng->generateDouble());
        }
        brg = std::fmod(brg + 720.0, 360.0);

        pkt.bearingDeg = brg;
        pkt.levelDbm = p.receivedDbm + fadeDb;
        pkt.flags |= faraz::PacketFlagHasDf;
    }

    // ---- Spectrum, built in linear power ----
    const int n = std::min(kDefaultBins, faraz::kMaxPacketBins);
    pkt.binCount = static_cast<quint32>(n);
    pkt.flags |= faraz::PacketFlagHasSpec;

    const double fStart = p.centerFreqHz - p.spanHz * 0.5;
    const double binHz = p.spanHz / static_cast<double>(n - 1);
    std::vector<float> lin(static_cast<size_t>(n));

    // Noise floor: mean of 4 exponential powers ~ averaged periodogram (about +-2 dB),
    // and the floor itself breathes slowly.
    m_noiseWalk = 0.98 * m_noiseWalk + gauss(rng) * 0.15;
    const double floorLin = std::pow(10.0, (p.noiseFloorDbm + m_noiseWalk) / 10.0);
    auto expRand = [&]() { return -std::log(1.0 - rng->generateDouble()); };
    for (int i = 0; i < n; ++i) {
        lin[static_cast<size_t>(i)] = static_cast<float>(
            floorLin * 0.25 * (expRand() + expRand() + expRand() + expRand()));
    }

    auto addSignal = [&](double fc, double bw, double levelDb) {
        const double halfBw = bw * 0.5;
        const double reach = halfBw + 0.35 * bw;    // where the skirt hits the 70 dB clamp
        const int i0 = std::max(0, static_cast<int>(std::floor((fc - reach - fStart) / binHz)));
        const int i1 = std::min(n - 1, static_cast<int>(std::ceil((fc + reach - fStart) / binHz)));
        for (int i = i0; i <= i1; ++i) {
            const double df = std::abs(fStart + i * binHz - fc);
            const double att = (df <= halfBw) ? 0.0
                                              : std::min(70.0, 70.0 * (df - halfBw) / (0.35 * bw));   // steep skirt
            const double ripple = (rng->generateDouble() - 0.5) * 1.2;
            lin[static_cast<size_t>(i)] += static_cast<float>(
                std::pow(10.0, (levelDb - att + ripple) / 10.0));
        }
    };

    // Background emitters: bursts + slow fading
    for (auto &e : m_bg) {
        if (e.meanOn > 0 && --e.ticksLeft <= 0) {
            e.on = !e.on;
            const int mean = e.on ? e.meanOn : e.meanOff;
            e.ticksLeft = 1 + static_cast<int>(rng->bounded(std::max(2, mean * 2)));
        }
        e.fadeDb = static_cast<float>(0.97 * e.fadeDb + gauss(rng) * 0.4);
        e.fadeDb = std::clamp(e.fadeDb, -3.f, 3.f);

        if (e.on) {
            addSignal(p.centerFreqHz + e.frac * p.spanHz, e.bwHz, e.levelDbm + e.fadeDb);
        }
    }

    // The transmitter you are actually hunting
    if (hasValidTx && p.detected) {
        addSignal(p.txFreqHz, p.txBandwidthHz, p.receivedDbm + fadeDb);
    }

    for (int i = 0; i < n; ++i) {
        const float v = 10.0f * std::log10(lin[static_cast<size_t>(i)]);
        pkt.bins[i] = std::clamp(v, -140.0f, -20.0f);
    }

    return pkt;
}
