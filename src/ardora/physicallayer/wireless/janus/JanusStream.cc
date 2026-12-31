// SPDX-License-Identifier: LGPL-3.0-or-later
#include <complex>
#include "ardora/physicallayer/wireless/janus/JanusStream.h"
#include "ardora/physicallayer/wireless/janus/JanusCancellation.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "ardora/linklayer/janus/JanusAnnexD.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::physicallayer {

void JanusSampleStream::append(std::vector<double>& block, const std::vector<double>& noise,
        const JanusFrontEnd& frontEnd, bool listening)
{
    std::vector<double> input;
    frontEnd.process(block, noise, rate, engine, state, input);
    raw.insert(raw.end(), input.begin(), input.end());
    next += block.size();
    // MAC observations span 16 unextended chip intervals. Allow for
    // clock offset and a second observation in the same event.
    while (raw.size() > 40 * janusSamplesPerChip)
        raw.pop_front();
    if (listening)
        residual.insert(residual.end(), block.begin(), block.end());
    else {
        residual.clear();
        pending.clear();
        search = next;
    }
}

double JanusSampleStream::power(int64_t first, int64_t last) const
{
    const int64_t begin = next - int64_t(raw.size());
    if (first < begin || last > next || first >= last)
        throw cRuntimeError("JANUS sensing window outside retained samples");
    // Parseval over the 26 tone bins. Zero pad the final partial window.
    double sum = 0;
    for (int64_t start = first; start < last; start += janusSamplesPerChip) {
        const int count = std::min<int64_t>(janusSamplesPerChip, last - start);
        for (int k = 0; k < 26; ++k) {
            const auto phase = std::polar(1.0, -2*M_PI*(options.grid.firstBin + k)/janusSamplesPerChip);
            std::complex<double> projection = 0;
            for (int j = 0; j < count; ++j)
                projection = projection * phase + raw[start - begin + j];
            sum += 2 * std::norm(projection) / janusSamplesPerChip;
        }
    }
    return sum / (last - first);
}

std::vector<Packet *> JanusSampleStream::detect()
{
    const int chip = options.grid.chipSize();
    const int64_t base = next - int64_t(residual.size());
    auto slice = [&](int64_t first, int64_t end) {
        return std::vector<double>(residual.begin() + (first - base), residual.begin() + (end - base));
    };
    auto scan = [&](int64_t start, int depth) {
        const auto result = scanJanusPreambles(slice(start, start + 66 * chip), options,
                maxHypotheses, threshold, adaptiveDetection, stagedSearch);
        ++searches;
        projections += result.projections;
        lastThreshold = result.threshold;
        for (auto lock : result.locks) {
            if (lock.hits < 20)
                continue;
            const int64_t onset = start + std::llround(lock.onset);
            const bool duplicate = std::any_of(pending.begin(), pending.end(), [&](const Pending& candidate) {
                return std::abs(double(candidate.first - onset) + candidate.lock.onset) < 2 * chip &&
                        (maxHypotheses == 1 || std::abs(candidate.lock.scale - lock.scale) < .006);
            });
            if (duplicate)
                continue;
            ++triggers;
            const int64_t first = std::max(base, onset - chip);
            lock.onset += start - first;
            const auto duration = int64_t(std::ceil(double(janus::baselineChips) * chip / lock.scale));
            pending.push_back({first, onset + duration + chip, lock, janus::baselineChips, depth});
        }
    };
    // Each search admits 32 new candidate chip starts, plus the complete
    // preamble and two guard chips. No arrival timestamps enter this loop.
    while (search + 66 * chip <= next) {
        scan(search, 0);
        search += 32 * chip;
    }

    std::vector<Packet *> packets;
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->due > next) {
            ++it;
            continue;
        }
        auto samples = slice(it->first, next);
        auto result = demodulateJanusSamples(samples, it->chips, options, it->lock);
        const auto& bytes = result.bytes;
        if (bytes.size() < 8 || (bytes[0] >> 4 != 4 && bytes[0] >> 4 != 3)) {
            ++rejected;
            it = pending.erase(it);
            continue;
        }
        const bool chat = !options.referenceV3 && bytes[1] == 11 && (bytes[2] >> 2) == 2;
        const int64_t onset = it->first + std::llround(result.onset);
        const bool duplicate = std::any_of(delivered.begin(), delivered.end(), [&](const Delivery& frame) {
            return std::abs(frame.onset - onset) < 2 * chip && frame.bytes == bytes;
        });
        if (duplicate || (chat && janus::janusChatLength(bytes[3] & 3, bytes[4] >> 3) < 3)) {
            ++rejected;
            it = pending.erase(it);
            continue;
        }
        const int v3Length = options.referenceV3 ? janus::janusV3CargoSize(bytes) : -1;
        if ((chat || v3Length > 0) && it->chips == janus::baselineChips) {
            const int length = chat ? janus::janusChatLength(bytes[3] & 3, bytes[4] >> 3) : v3Length;
            it->chips += 16 * (length + 1);
            it->due = it->first + int64_t(std::ceil(it->lock.onset + double(it->chips) * chip / it->lock.scale)) + chip;
            continue;
        }
        // A CRC-valid prefix can reserve airtime even if the cargo fails.
        // Chat cancellation requires its CRC; v3 raw cargo has no cargo CRC.
        const auto duration = SimTime(176.0 * chip / options.grid.rate());
        auto packet = new Packet("JANUS sample detection", makeShared<BytesChunk>(bytes));
        const bool valid = !chat || (bytes.size() > 8 && janus::validateJanusChat(*packet, duration, true));
        if (chat) {
            auto bins = janus::encodeJanusTones(bytes);
            if (bytes.size() == 8)
                bins.resize(176 + 64, 255);
            packet->eraseAll();
            packet->insertAtBack(makeShared<BytesChunk>(bins));
        }
        packet->addTag<PacketProtocolTag>()->setProtocol(chat ? &janus::janusToneProtocol : &janus::janusProtocol);
        auto ind = packet->addTag<janus::JanusAcquisitionInd>();
        ind->setFrequencyScale(result.scale);
        ind->setMatchedChips(result.hits);
        auto timing = packet->addTag<SignalTimeInd>();
        const double start = std::max(0.0, (it->first + result.onset) / rate);
        timing->setStartTime(start);
        timing->setEndTime(std::min(next / rate, start + double(it->chips) * chip / (result.scale * rate)));
        packets.push_back(packet);
        if (valid) {
            delivered.push_back({onset, bytes});
            ++decoded;
        }
        else
            ++rejected;
        if (valid && cancellation && it->depth < cancellationPasses &&
                cancelJanusSamples(samples, result, options, cancellationDelay)) {
            ++cancelled;
            const auto first = it->first;
            std::copy(samples.begin(), samples.end(), residual.begin() + (first - base));
            // An overlapping preamble in the same search window may have
            // been masked. Reacquire on the residual and let the usual
            // scheduling logic wait for the weaker frame's own final chip.
            auto index = it - pending.begin();
            const int depth = it->depth + 1;
            pending.erase(it);
            scan(first, depth);
            it = pending.begin() + index;
        }
        else
            it = pending.erase(it);
    }
    int64_t retain = std::max(base, search - chip);
    for (const auto& candidate : pending)
        retain = std::min(retain, candidate.first);
    // Retain identities only while another lock could cover that onset.
    delivered.erase(std::remove_if(delivered.begin(), delivered.end(), [&](const Delivery& frame) {
        return frame.onset + 2 * chip < retain;
    }), delivered.end());
    residual.erase(residual.begin(), residual.begin() + (retain - base));
    return packets;
}

} // namespace inet::physicallayer
