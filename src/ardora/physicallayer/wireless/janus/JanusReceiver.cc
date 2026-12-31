// SPDX-License-Identifier: LGPL-3.0-or-later

#include <array>
#include <random>
#include "ardora/physicallayer/wireless/janus/JanusStream.h"
#include "ardora/physicallayer/wireless/janus/JanusFrontEnd.h"
#include "ardora/physicallayer/wireless/janus/JanusSampleChannel.h"
#include "ardora/physicallayer/wireless/janus/JanusSampleArrival.h"
#include "ardora/physicallayer/wireless/janus/JanusSamples.h"
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IPropagation.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalNoise.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionDecision.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"
#include "inet/physicallayer/wireless/generic/GenericReceiver.h"

namespace inet::physicallayer {

namespace {

// The medium supplies a band-wide power density. Concentrate each JANUS
// chip's received energy in its selected rectangular slot. Non-JANUS
// interference and background noise already have their own spectra.
struct Burst
{
    const IReception *reception;
    const DimensionalReceptionAnalogModel *analog;
    const JanusSymbols *symbols;
    int count;
    Hz width;
    Hz low;

    double frequencyScale = 1;
    simtime_t tail;
    const JanusSampleArrival *timing = nullptr;

    Burst(const IReception *rx, bool modelDoppler) :
        reception(rx),
        analog(check_and_cast<const DimensionalReceptionAnalogModel *>(rx->getAnalogModel())),
        symbols(dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel())),
        count(symbols ? janus::preambleChips + symbols->getDataSymbolLength() : 1),
        width(analog->getBandwidth() / 26.0),
        low(analog->getCenterFrequency() - analog->getBandwidth() / 2.0)
    {
        if (!symbols)
            return;
        auto target = rx->getReceiverRadio();
        if (auto timedArrival = dynamic_cast<const JanusSampleArrival *>(
                target->getMedium()->getArrival(target, rx->getTransmission()))) {
            timing = timedArrival;
            frequencyScale = timedArrival->scale;
            tail = timedArrival->tail;
            return;
        }
        if (!modelDoppler)
            return;
        // Constant radial velocities in a stationary medium. INET retains
        // ownership of arrival times. Only the frequency axis is transformed.
        auto direction = rx->getStartPosition() - rx->getTransmission()->getStartPosition();
        if (direction.length() == 0)
            return;
        direction.normalize();
        auto radio = rx->getReceiverRadio();
        const double c = radio->getMedium()->getPropagation()->getPropagationSpeed().get();
        const double source = symbols->getSourceVelocity() * direction;
        const double receiver = radio->getAntenna()->getMobility()->getCurrentVelocity() * direction;
        if (!std::isfinite(c) || !(std::abs(source) < c && std::abs(receiver) < c))
            throw cRuntimeError("JANUS Doppler requires finite subsonic radial velocities");
        frequencyScale = (c - receiver) / (c - source);
    }

    simtime_t boundary(int i) const
    {
        return reception->getStartTime() + (reception->getDuration() - tail) * (double(i) / count);
    }

    Hz lowerEdge(int i) const { return low + width * symbols->getBin(i); }

    double energy(simtime_t start, simtime_t end, Hz lower, Hz upper) const
    {
        auto first = std::max(start, reception->getStartTime());
        auto last = std::min(end, reception->getEndTime());
        if (last <= first)
            return 0;
        if (!symbols)
            return analog->getPower()->getIntegral({{simsec(first), lower}, {simsec(last), upper}, 3, 0, 0}).get();
        // Integrate in emitted frequency coordinates to preserve total power.
        lower = lower / frequencyScale;
        upper = upper / frequencyScale;
        // A broadband table describes a static channel with one direct-time
        // reference for every path. Evaluate each delayed path on that timeline,
        // then sum powers because unlike grids cannot be mixed coherently.
        const bool broadband = timing && std::any_of(timing->rays.begin(), timing->rays.end(),
                [](const JanusSampleRay& ray) { return !ray.frequencyGain.empty() || !ray.attenuation.empty(); });
        auto integrate = [&](simtime_t directFirst, simtime_t directLast, const JanusSampleRay *ray) {
            // Begin one chip early to include a rounded boundary. Clip both
            // dimensions, including when interferers run at another chip rate.
            int index = std::max(0, int((directFirst - reception->getStartTime()) /
                    reception->getDuration() * count) - 1);
            double sum = 0;
            for (; index < count && boundary(index) < directLast; ++index) {
                const auto left = std::max(lower, lowerEdge(index));
                const auto right = std::min(upper, lowerEdge(index) + width);
                if (left >= right)
                    continue;
                auto chipEnergy = [&](simtime_t begin, simtime_t finish) {
                    const auto duration = boundary(index + 1) - boundary(index);
                    const double factor = symbols->meanPowerFactor((begin - boundary(index)) / duration,
                            (finish - boundary(index)) / duration);
                    return 26 * factor * analog->getPower()->getIntegral(
                            {{simsec(begin), left}, {simsec(finish), right}, 3, 0, 0}).get();
                };
                if (ray)
                    sum += janusRayEnergy(*ray, first, last, boundary(index), boundary(index + 1),
                            lowerEdge(index).get(), chipEnergy);
                else {
                    const auto begin = std::max(directFirst, boundary(index));
                    const auto finish = std::min(directLast, boundary(index + 1));
                    if (begin < finish)
                        sum += chipEnergy(begin, finish);
                }
            }
            return sum;
        };
        if (!broadband)
            return integrate(first, last, nullptr);
        double total = 0;
        for (const auto& ray : timing->rays) {
            const auto directFirst = std::max(first - ray.delay, reception->getStartTime());
            const auto directLast = std::min(last - ray.delay, reception->getEndTime() - tail);
            if (directFirst < directLast)
                total += integrate(directFirst, directLast, &ray);
        }
        return total;
    }
};

struct Acquisition
{
    double scale = 1;
    int hits = 0;
};

struct JanusDecision : ReceptionDecision
{
    const std::vector<uint8_t> decoded;
    const Acquisition acquisition;
    JanusDecision(const IReception *rx, bool possible, bool attempted, std::vector<uint8_t> bytes, Acquisition acquisition) :
        ReceptionDecision(rx, IRadioSignal::SIGNAL_PART_WHOLE, possible, attempted, !bytes.empty()),
        decoded(std::move(bytes)), acquisition(acquisition) {}
};

} // namespace

class JanusReceiver : public GenericReceiver, public cListener, public JanusSampleSource
{
  private:
    bool chipDecoding = false;
    bool acquire = false;
    bool modelDoppler = false;
    bool compensate = false;
    int minimumHits = 32;

    bool sampleDecoding = false;
    JanusSampleOptions sampleOptions;
    JanusSampleChannel channel;
    JanusFrontEnd frontEnd;
    double clockRate = 1;
    double variation = 0;
    int echoSpacing = 0;
    std::vector<double> echoGains;

    bool continuous = false;
    struct Segment {
        int id;
        int64_t first;
        std::vector<double> data;
    };
    std::vector<Segment> stream;

    bool freeRunning = false;
    bool listening = false;
    JanusSampleStream sampler;

    bool autonomous() const override { return freeRunning; }

    simtime_t sampleInterval() const override
    {
        return SimTime(16.0 / sampleOptions.grid.spacing);
    }

    void advance(simtime_t now)
    {
        const double rate = sampler.rate;
        const int64_t end = std::llround(now.dbl() * rate);
        if (end <= sampler.next)
            return;
        const int64_t first = sampler.next;
        std::vector<double> block(end - first);
        for (const auto& segment : stream) {
            const int64_t begin = std::max(first, segment.first);
            const int64_t stop = std::min(end, segment.first + int64_t(segment.data.size()));
            for (int64_t j = begin; j < stop; ++j)
                block[j-first] += segment.data[j-segment.first];
        }
        // Query the actual listening interval even if no packet triggered
        // a reception. Compatible signals already contribute passband samples.
        const auto radio = check_and_cast<const IRadio *>(getParentModule());
        const auto position = radio->getAntenna()->getMobility()->getCurrentPosition();
        const simtime_t begin = first / rate;
        auto window = std::unique_ptr<const IListening>(createListening(radio, begin, now, position, position));
        auto interference = std::unique_ptr<const IInterference>(radio->getMedium()->computeInterference(radio, window.get()));
        const auto grid = sampler.options.grid;
        const Hz low(grid.firstBin * grid.spacing), high((grid.firstBin + 26) * grid.spacing);
        const auto bg = check_and_cast_nullable<const DimensionalNoise *>(interference->getBackgroundNoise());
        double energy = bg ? bg->getPower()->getIntegral({{simsec(begin), low}, {simsec(now), high}, 3, 0, 0}).get() : 0;
        for (auto rx : *interference->getInterferingReceptions()) {
            const Burst other(rx, modelDoppler);
            if (!compatible(other))
                energy += other.energy(begin, now, low, high);
        }
        const double sigma = std::sqrt(energy / (now - begin).dbl() * rate / (52 * grid.spacing));
        sampler.append(block, std::vector<double>(block.size(), sigma), frontEnd, listening);
    }

    void receiveSignal(cComponent *, simsignal_t id, intval_t mode, cObject *) override
    {
        if (id == IRadio::radioModeChangedSignal && freeRunning) {
            advance(simTime());
            listening = mode == IRadio::RADIO_MODE_RECEIVER || mode == IRadio::RADIO_MODE_TRANSCEIVER;
            if (!listening) {
                sampler.pending.clear();
                sampler.residual.clear();
                sampler.search = sampler.next;
            }
        }
    }

    double observedPower(simtime_t start, simtime_t end) override
    {
        advance(end);
        return sampler.power(std::llround(start.dbl() * sampler.rate), std::llround(end.dbl() * sampler.rate));
    }

    std::vector<Packet *> pollSamples(simtime_t now, bool enabled) override
    {
        advance(now);
        if (listening && enabled)
            return sampler.detect();
        return {};
    }

    using cListener::finish;
    void finish() override
    {
        GenericReceiver::finish();
        if (freeRunning) {
            recordScalar("sample searches", sampler.searches);
            recordScalar("sample spectral projections", sampler.projections);
            recordScalar("sample triggers", sampler.triggers);
            recordScalar("sample rejected", sampler.rejected);
            recordScalar("sample decoded", sampler.decoded);
            recordScalar("sample cancellations", sampler.cancelled);
        }
    }

    bool compatible(const Burst& other) const
    {
        const auto grid = sampleOptions.grid;
        return other.symbols && other.width == Hz(grid.spacing) && other.low == Hz(grid.firstBin * grid.spacing) &&
                other.reception->getTransmission()->getPreambleDuration() ==
                janus::janusChipDuration(Hz(26 * grid.spacing), janus::preambleChips) * grid.multiplier;
    }

    void render(std::vector<double>& samples, const Burst& burst, double onset) const
    {
        std::vector<double> amplitudes(burst.count);
        for (int i = 0; i < burst.count; ++i) {
            const auto begin = burst.boundary(i), end = burst.boundary(i+1);
            const auto low = burst.lowerEdge(i);
            // The dimensional medium spreads power over 26 slots.
            // Convert RMS power to peak amplitude before tapering.
            const double energy = burst.analog->getPower()->getIntegral(
                    {{simsec(begin), low}, {simsec(end), low + burst.width}, 3, 0, 0}).get();
            amplitudes[i] = std::sqrt(52 * energy / (end - begin).dbl());
        }
        if (burst.timing) {
            for (const auto& ray : burst.timing->rays) {
                if (!ray.points.empty()) {
                    const auto grid = sampleOptions.grid;
                    grid.validate();
                    const double rate = grid.rate();
                    const double length = double(grid.chipSize()) * amplitudes.size();
                    if (!std::isfinite(onset) || !std::isfinite(clockRate) || !(clockRate > 0) ||
                            !std::isfinite(variation) || !(std::abs(variation) < 1) || samples.size() > INT_MAX)
                        throw cRuntimeError("Invalid JANUS moving ray sample timing");
                    size_t segment = 0;
                    const int first = int(std::max(0.0, std::min(double(samples.size()),
                            std::ceil(onset + ray.points.front().arrival * rate * clockRate))));
                    for (int i = first; i < int(samples.size()); ++i) {
                        const double arrival = (i - onset) / (rate * clockRate);
                        while (segment + 1 < ray.points.size() && ray.points[segment + 1].arrival < arrival)
                            ++segment;
                        if (segment + 1 == ray.points.size())
                            break;
                        const auto& a = ray.points[segment];
                        const auto& b = ray.points[segment + 1];
                        const double f = (arrival - a.arrival) / (b.arrival - a.arrival);
                        const double time = (a.emission + f * (b.emission - a.emission)) * rate;
                        const double t = time + variation * length / (2 * M_PI) * (1 - std::cos(2 * M_PI * time / length));
                        if (t < 0 || t >= length)
                            continue;
                        const int k = int(t / grid.chipSize());
                        const double j = t - k * grid.chipSize();
                        const double envelope = burst.symbols->amplitude(std::min(1.0, j / (grid.chipSize() - 1)));
                        const double gain = a.amplitude + f * (b.amplitude - a.amplitude);
                        samples[i] += amplitudes[k] * gain * envelope * std::cos(2 * M_PI *
                                (grid.firstBin + burst.symbols->getBin(k)) * (j + 1) / janusSamplesPerChip);
                    }
                    continue;
                }
                auto path = amplitudes;
                for (size_t k = 0; k < path.size(); ++k) {
                    const double frequency = (sampleOptions.grid.firstBin + burst.symbols->getBin(k)) *
                            double(sampleOptions.grid.spacing);
                    path[k] *= janusRayGain(ray, frequency);
                }
                const double start = onset + ray.delay.dbl() * sampleOptions.grid.rate() * clockRate;
                addJanusSamples(samples, *burst.symbols, path, start, ray.scale / clockRate, variation, sampleOptions.grid);
            }
        }
        else
            addJanusSamples(samples, *burst.symbols, amplitudes, onset, burst.frequencyScale / clockRate, variation, sampleOptions.grid);
    }

    void applyChannel(std::vector<double>& samples, double rate, double first) const
    {
        // Work backwards so each delayed path uses the original mixture.
        for (int i = int(samples.size()) - 1; i >= echoSpacing && !echoGains.empty(); --i) {
            int delay = echoSpacing;
            for (double gain : echoGains) {
                if (delay > i)
                    break;
                samples[i] += gain * samples[i-delay];
                delay += echoSpacing;
            }
        }
        channel.apply(samples, rate, first);
    }

    // Snapshot when the medium has installed the arrival. Never retain a
    // borrowed reception after the communication cache removes its owner.
    void receiveSignal(cComponent *, simsignal_t id, cObject *object, cObject *) override
    {
        auto tx = check_and_cast<const ITransmission *>(object);
        if (id == IRadioMedium::signalRemovedSignal) {
            stream.erase(std::remove_if(stream.begin(), stream.end(),
                    [&](const Segment& segment) { return segment.id == tx->getId(); }), stream.end());
            return;
        }
        auto radio = check_and_cast<const IRadio *>(getParentModule());
        if (tx->getTransmitterRadioId() == radio->getId() || !dynamic_cast<const JanusSymbols *>(tx->getSymbolModel()))
            return;
        auto medium = radio->getMedium();
        if (!medium->getArrival(radio, tx))
            return;
        Burst burst(medium->getReception(radio, tx), modelDoppler);
        if (!compatible(burst))
            return;
        if (!burst.timing)
            throw cRuntimeError("JANUS continuous sampling requires JanusSamplePropagation");
        const double rate = sampleOptions.grid.rate() * clockRate;
        if (burst.timing->channelTail.dbl() * rate + 1 < echoSpacing * echoGains.size() + std::ceil(rate * channel.tailSeconds()))
            throw cRuntimeError("Set JANUS propagation tailDuration to cover receiver echoes and FIR delay");
        const double arrival = burst.reception->getStartTime().dbl() * rate;
        const double duration = burst.reception->getDuration().dbl() * rate;
        if (!(duration > 0 && duration < INT_MAX/2 && arrival < double(INT64_MAX)/2))
            throw cRuntimeError("JANUS continuous arrival exceeds sample index range");
        const int64_t first = std::floor(arrival);
        Segment segment{tx->getId(), first, std::vector<double>(std::ceil(duration + 1))};
        render(segment.data, burst, arrival - first);
        applyChannel(segment.data, rate, first / rate);
        stream.push_back(std::move(segment));
    }

    std::vector<uint8_t> decodeSamples(const Burst& signal, const std::vector<Burst>& others,
            const DimensionalNoise *background, Acquisition& estimate) const
    {
        const auto grid = sampleOptions.grid;
        const double rate = grid.rate() * clockRate;
        const int chip = grid.chipSize();
        const auto start = signal.reception->getStartTime();
        const double arrival = start.dbl() * rate;
        const int lead = continuous ? 8 * chip : chip;
        const double onset = lead + (arrival - std::floor(arrival));
        // The optional sample propagation model schedules stretch and tail.
        // Other media retain their own event times.
        if (signal.frequencyScale < 0.95 || signal.frequencyScale > 1.05)
            return {};
        const double span = std::ceil(double(signal.count) * chip * clockRate / signal.frequencyScale);
        const double tail = echoSpacing * echoGains.size() + std::ceil(rate * channel.tailSeconds());
        if (signal.timing && signal.timing->channelTail.dbl() * rate + 1 < tail)
            throw cRuntimeError("Set JANUS propagation tailDuration to cover receiver echoes and FIR delay");
        const double total = continuous ? std::ceil(onset + signal.reception->getDuration().dbl() * rate) :
                span + 3*chip + std::max(tail, std::ceil(signal.tail.dbl() * rate));
        if (!(total <= INT_MAX / 2))
            throw cRuntimeError("JANUS sample recording exceeds native index range");
        const int length = span;
        std::vector<double> samples(total);
        bool overlap = false;
        if (continuous) {
            // Assemble the observed time interval from the persistent
            // passband stream. Idle gaps require no allocated samples.
            const int64_t first = int64_t(std::floor(arrival)) - lead;
            for (const auto& segment : stream) {
                const int64_t offset = segment.first - first;
                const int64_t end = std::min<int64_t>(samples.size(), offset + int64_t(segment.data.size()));
                for (int64_t j = std::max<int64_t>(0, offset); j < end; ++j)
                    samples[j] += segment.data[j-offset];
            }
        }
        else {
            render(samples, signal, onset);
            if (!ignoreInterference)
                for (const auto& other : others)
                    if (compatible(other)) {
                        render(samples, other, onset + (other.reception->getStartTime() - start).dbl() * rate);
                        overlap = true;
                    }
            applyChannel(samples, rate, start.dbl() - onset / rate);
        }
        // Keep a repeated decision deterministic without advancing a global RNG.
        const uint64_t ticks = start.raw();
        std::seed_seq seed{uint32_t(par("sampleNoiseSeed").intValue()), uint32_t(getId()),
                uint32_t(ticks), uint32_t(ticks >> 32)};
        std::mt19937 engine(seed);
        std::vector<double> deviations;
        if (!ignoreInterference) {
            deviations.resize(samples.size());
            const auto upper = signal.low + signal.analog->getBandwidth();
            for (int i = 0; i < signal.count; ++i) {
                const auto begin = signal.boundary(i), end = signal.boundary(i+1);
                double energy = background ? background->getPower()->getIntegral(
                        {{simsec(begin), signal.low}, {simsec(end), upper}, 3, 0, 0}).get() : 0;
                for (const auto& other : others)
                    if (!compatible(other))
                        energy += other.energy(begin, end, signal.low, upper);
                // White real noise puts bandwidth / (rate/2) of its variance in band.
                const double sigma = std::sqrt(energy / (end - begin).dbl() * rate / (52 * grid.spacing));
                const int first = i == 0 ? 0 : std::min<int64_t>(samples.size(), lead + length * int64_t(i) / signal.count);
                const int last = i+1 == signal.count ? int(samples.size()) : std::min<int64_t>(samples.size(), lead + length * int64_t(i+1) / signal.count);
                for (int j = first; j < last; ++j)
                    deviations[j] = sigma;
            }
        }
        frontEnd.apply(samples, deviations, rate, engine);
        auto result = receiveJanusSamples(samples, sampleOptions.blind ? 0 : signal.count, sampleOptions);
        if (result.bytes.size() > 8 && janus::baselineChips + 16*(result.bytes.size()-7) != size_t(signal.count))
            result.bytes.resize(8);
        estimate = {result.scale, result.hits};
        EV_DEBUG << "JANUS samples onset=" << result.onset << " scale=" << result.scale
                 << " finalScale=" << result.finalScale << " hits=" << result.hits
                 << " bytes=" << result.bytes.size() << "\n";
        // INET associates this decision with a specific transmission. A
        // stronger neighbor's valid baseline must not inherit its identity.
        if ((overlap || continuous) && !result.bytes.empty()) {
            const auto decoded = sampleOptions.referenceV3 ? (result.bytes.size() == 8 ? janus::encodeJanusV3BaselineTones(result.bytes) :
                    janus::encodeJanusV3Tones(result.bytes)) :
                    janus::encodeJanusTones(result.bytes);
            for (size_t i = janus::preambleChips; i < decoded.size(); ++i) {
                if (decoded[i] == signal.symbols->getBin(i))
                    continue;
                if (i < janus::baselineChips)
                    return {};
                // Two senders may use the same header with different text.
                // Preserve the reservation without attributing another cargo.
                result.bytes.resize(8);
                break;
            }
        }
        return result.bytes;
    }

    std::vector<uint8_t> decode(const IReception *rx, const IInterference *interference, Acquisition& estimate) const
    {
        const Burst signal(rx, modelDoppler);
        std::vector<Burst> others;
        for (auto arrival : *interference->getInterferingReceptions())
            others.emplace_back(arrival, modelDoppler);
        auto background = check_and_cast_nullable<const DimensionalNoise *>(interference->getBackgroundNoise());
        if (sampleDecoding)
            return decodeSamples(signal, others, background, estimate);
        std::vector<uint8_t> bins(signal.count);
        auto noiseEnergy = [&](simtime_t start, simtime_t end, Hz low, Hz high) {
            if (ignoreInterference)
                return 0.0;
            double noise = background ? background->getPower()->getIntegral({{simsec(start), low}, {simsec(end), high}, 3, 0, 0}).get() : 0;
            for (const auto& other : others)
                noise += other.energy(start, end, low, high);
            return noise;
        };
        if (acquire) {
            // Search the known sequence independently of the simulated
            // velocity. Energy outside the candidate slot counts as leakage.
            double best = -1;
            std::array<double, janus::preambleChips> energies;
            for (int i = 0; i < janus::preambleChips; ++i)
                energies[i] = signal.energy(signal.boundary(i), signal.boundary(i + 1), Hz(0), Hz(INFINITY));
            const int limit = compensate ? 20 : 0;
            for (int step = -limit; step <= limit; ++step) {
                const double candidate = 1 + step * 0.001;
                double score = 0;
                int hits = 0;
                for (int i = 0; i < janus::preambleChips; ++i) {
                    const auto start = signal.boundary(i);
                    const auto end = signal.boundary(i + 1);
                    const auto low = (signal.low + signal.width * janus::janusPreambleBin(i)) * candidate;
                    const auto high = low + signal.width * candidate;
                    const double matched = signal.energy(start, end, low, high);
                    const double total = energies[i];
                    const double noise = noiseEnergy(start, end, low, high);
                    if (matched > snirThreshold * (noise + std::max(0.0, total - matched)))
                        ++hits;
                    if (total + noise > 0)
                        score += matched / (total + noise);
                }
                if (score > best) {
                    best = score;
                    estimate = {candidate, hits};
                }
            }
            if (estimate.hits < minimumHits)
                return {};
            for (int i = 0; i < janus::preambleChips; ++i)
                bins[i] = janus::janusPreambleBin(i);
        }
        for (int i = acquire ? janus::preambleChips : 0; i < signal.count; ++i) {
            const auto start = signal.boundary(i);
            const auto end = signal.boundary(i + 1);
            if (acquire) {
                const double scale = estimate.scale;
                const int first = 2 * janus::janusTonePair(i);
                const auto lower = (signal.low + signal.width * first) * scale;
                const auto middle = lower + signal.width * scale;
                const auto upper = middle + signal.width * scale;
                const double zero = signal.energy(start, end, lower, middle);
                const double one = signal.energy(start, end, middle, upper);
                const double noise = one > zero ? noiseEnergy(start, end, middle, upper) : noiseEnergy(start, end, lower, middle);
                const double total = signal.energy(start, end, Hz(0), Hz(INFINITY));
                const double wanted = std::max(zero, one);
                bins[i] = wanted > snirThreshold * (noise + std::max(0.0, total - wanted)) ? first + (one > zero) : 255;
            }
            else {
                const auto low = signal.lowerEdge(i);
                const auto high = low + signal.width;
                const double wanted = signal.energy(start, end, low, high);
                bins[i] = ignoreInterference || wanted > noiseEnergy(start, end, low, high) * snirThreshold ? signal.symbols->getBin(i) : 255;
            }
        }
        auto bytes = janus::correctJanusFrame(bins);
        if (!bytes.empty() || signal.count == janus::baselineChips)
            return bytes;
        bins.resize(janus::baselineChips);
        return janus::correctJanusFrame(bins);
    }

  protected:
    void initialize(int stage) override
    {
        GenericReceiver::initialize(stage);
        if (stage == INITSTAGE_LAST && continuous) {
            auto radio = check_and_cast<IRadio *>(getParentModule());
            auto medium = check_and_cast<cModule *>(const_cast<IRadioMedium *>(radio->getMedium()));
            if (!medium->getSubmodule("propagation") || !medium->getSubmodule("propagation")->hasPar("tailDuration"))
                throw cRuntimeError("JANUS continuous sampling requires JanusSamplePropagation");
            if (freeRunning) {
                listening = radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER || radio->getRadioMode() == IRadio::RADIO_MODE_TRANSCEIVER;
                getParentModule()->subscribe(IRadio::radioModeChangedSignal, this);
                sampler.next = sampler.search = std::llround(simTime().dbl() * sampler.rate);
            }
            medium->subscribe(IRadioMedium::signalAddedSignal, this);
            medium->subscribe(IRadioMedium::signalRemovedSignal, this);
        }
        if (stage == INITSTAGE_LOCAL) {
            chipDecoding = par("chipDecoding");
            acquire = par("preambleAcquisition");
            modelDoppler = par("modelDoppler");
            compensate = par("compensateDoppler");
            minimumHits = par("minimumPreambleHits");
            sampleDecoding = par("sampleDecoding");
            freeRunning = par("sampleAutonomous");
            if ((freeRunning && (!sampleDecoding || !par("sampleContinuous").boolValue())) ||
                    (!freeRunning && par("sampleCancellation").boolValue()))
                throw cRuntimeError("JANUS autonomous sampling requires sample decoding and buffering, cancellation requires autonomous sampling");
            if (!sampleDecoding && (par("sampleContinuous").boolValue() || par("sampleBlind").boolValue() || par("sampleAdaptive").boolValue() ||
                    par("sampleChatRecovery").boolValue() || par("sampleWeakPilot").boolValue() || par("sampleDynamicTracking").boolValue() || par("sampleWeakIntegration").boolValue() ||
                    par("sampleReferenceV3").boolValue() || par("sampleMotionSearch").boolValue() || par("sampleSparseChannel").boolValue() ||
                    par("sampleCoherent").boolValue() || par("samplePilotValidation").boolValue() || par("sampleChannelTracking").boolValue()))
                throw cRuntimeError("JANUS sample processing options require sampleDecoding");
            const auto maxEchoes = par("sampleMaxEchoes").intValue();
            if (maxEchoes < 1 || maxEchoes > 8 || (maxEchoes > 1 && !par("sampleSparseChannel").boolValue()))
                throw cRuntimeError("JANUS sampleMaxEchoes requires 1 to 8 paths and sampleSparseChannel for multiple echoes");
            if (sampleDecoding) {
                auto radio = getParentModule();
                if (chipDecoding || acquire || radio->par("separateReceptionParts").boolValue())
                    throw cRuntimeError("JANUS sample decoding requires whole signals, chipDecoding and preambleAcquisition disabled");
                const double spacing = Hz(radio->par("bandwidth")).get() / 26;
                const double low = Hz(radio->par("centerFrequency")).get() - 13 * spacing;
                if (!(spacing >= 80 && spacing <= 250 && low > 0 && low < 30000) ||
                        spacing != std::round(spacing) || std::fmod(low, spacing) != 0)
                    throw cRuntimeError("JANUS sample decoding requires a standard grid");
                sampleOptions.grid = {int(low / spacing), int(spacing), janus::checkedChipMultiplier(radio->par("chipMultiplier"))};
                sampleOptions.grid.validate();
                sampleOptions.compensate = compensate;
                sampleOptions.track = par("sampleTracking");
                continuous = par("sampleContinuous");
                if (continuous && ignoreInterference)
                    throw cRuntimeError("JANUS continuous sampling requires interference");
                sampleOptions.blind = continuous || par("sampleBlind").boolValue();
                sampleOptions.adaptive = par("sampleAdaptive");
                sampleOptions.referenceV3 = par("sampleReferenceV3");
                sampleOptions.motionSearch = par("sampleMotionSearch");
                sampleOptions.sparseChannel = par("sampleSparseChannel");
                sampleOptions.dynamicTracking = par("sampleDynamicTracking");
                sampleOptions.maxEchoes = maxEchoes;
                sampleOptions.chatRecovery = par("sampleChatRecovery");
                sampleOptions.weakPilot = par("sampleWeakPilot");
                if (sampleOptions.weakPilot && freeRunning)
                    throw cRuntimeError("JANUS sampleWeakPilot requires a bounded recording");
                sampleOptions.weakIntegration = par("sampleWeakIntegration");
                if ((sampleOptions.sparseChannel || sampleOptions.motionSearch || sampleOptions.dynamicTracking || sampleOptions.weakIntegration || sampleOptions.weakPilot) && sampleOptions.grid.multiplier != 1)
                    throw cRuntimeError("JANUS sample retries require the standard chip duration");
                if ((sampleOptions.motionSearch || sampleOptions.dynamicTracking) && !sampleOptions.compensate)
                    throw cRuntimeError("JANUS sample motion search requires Doppler compensation");
                sampleOptions.coherent = par("sampleCoherent");
                sampleOptions.pilotValidation = par("samplePilotValidation");
                sampleOptions.channelTracking = par("sampleChannelTracking");
                sampleOptions.equalize = sampleOptions.adaptive || sampleOptions.channelTracking || par("sampleEqualization").boolValue();
                clockRate = 1 + par("sampleClockPpm").doubleValue() * 1e-6;
                if (!(clockRate >= 0.98 && clockRate <= 1.02))
                    throw cRuntimeError("JANUS sampling clock must be within two percent of nominal");
                channel.load(par("sampleChannelFile").stringValue());
                if (par("sampleAdcBits").intValue() < 0 || par("sampleAdcBits").intValue() > 24)
                    throw cRuntimeError("Invalid JANUS ADC resolution");
                frontEnd = {par("sampleNoiseColor"), par("sampleImpulseRate"), par("sampleImpulseRms"),
                        par("sampleGain"), par("sampleAgcTarget"), par("sampleFullScale"), int(par("sampleAdcBits").intValue())};
                frontEnd.validate();
                if (freeRunning) {
                    sampler.options = sampleOptions;
                    sampler.rate = sampleOptions.grid.rate() * clockRate;
                    sampler.cancellation = par("sampleCancellation");
                    sampler.adaptiveDetection = par("sampleAdaptiveDetection");
                    sampler.stagedSearch = par("sampleStagedSearch");
                    auto bounded = [&](const char *name, int min, int max) {
                        auto value = par(name).intValue();
                        if (value < min || value > max)
                            throw cRuntimeError("JANUS %s must be between %d and %d", name, min, max);
                        return int(value);
                    };
                    sampler.maxHypotheses = bounded("sampleMaxHypotheses", 1, 8);
                    sampler.cancellationPasses = bounded("sampleCancellationPasses", 1, 8);
                    sampler.cancellationDelay = bounded("sampleCancellationDelay", 0, 128);
                    sampler.threshold = par("sampleDetectionThreshold");
                    if (!(sampler.threshold >= 0.015 && sampler.threshold <= 1))
                        throw cRuntimeError("JANUS sample detection threshold must be in [0.015, 1]");
                    std::seed_seq seed{uint32_t(par("sampleNoiseSeed").intValue()), uint32_t(getId())};
                    sampler.engine.seed(seed);
                }
                variation = par("sampleDopplerVariation");
                echoSpacing = par("sampleEchoSpacing");
                echoGains = cStringTokenizer(par("sampleEchoGains")).asDoubleVector();
                if (!(std::abs(variation) <= 0.02) || echoSpacing <= 0 || echoSpacing > sampleOptions.grid.rate() ||
                        echoGains.size() * echoSpacing > sampleOptions.grid.rate() ||
                        !std::all_of(echoGains.begin(), echoGains.end(), [](double g) { return std::isfinite(g); }))
                    throw cRuntimeError("Invalid JANUS sample channel: require at most 2 percent variation and finite echoes within one second");
            }
            else if ((acquire && !chipDecoding) || (modelDoppler && !acquire) || (compensate && !modelDoppler))
                throw cRuntimeError("JANUS compensation requires Doppler, Doppler requires acquisition and acquisition requires chip decoding");
            if (minimumHits < 1 || minimumHits > janus::preambleChips)
                throw cRuntimeError("JANUS minimumPreambleHits must be in 1..32");
        }
    }

  public:
    bool computeIsReceptionAttempted(const IListening *window, const IReception *rx, IRadioSignal::SignalPart part,
            const IInterference *interference) const override
    {
        return !freeRunning && GenericReceiver::computeIsReceptionAttempted(window, rx, part, interference);
    }

    bool computeIsReceptionPossible(const IListening *listening, const IReception *rx, IRadioSignal::SignalPart part) const override
    {
        if (dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel())) {
            auto radio = getParentModule();
            auto band = check_and_cast<const DimensionalReceptionAnalogModel *>(rx->getAnalogModel());
            const Hz bandwidth(radio->par("bandwidth"));
            if (band->getCenterFrequency() != Hz(radio->par("centerFrequency")) || band->getBandwidth() != bandwidth ||
                rx->getTransmission()->getPreambleDuration() != janus::janusChipDuration(bandwidth, janus::preambleChips) * radio->par("chipMultiplier").intValue())
                return false;
        }
        return GenericReceiver::computeIsReceptionPossible(listening, rx, part);
    }

    const IReceptionDecision *computeReceptionDecision(const IListening *listening, const IReception *rx,
            IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const override
    {
        if ((!chipDecoding && !sampleDecoding) || !dynamic_cast<const JanusSymbols *>(rx->getTransmission()->getSymbolModel()))
            return GenericReceiver::computeReceptionDecision(listening, rx, part, interference, snir);
        if (part != IRadioSignal::SIGNAL_PART_WHOLE)
            throw cRuntimeError("JANUS chip decoding requires whole-signal reception");
        const bool possible = computeIsReceptionPossible(listening, rx, part);
        const bool attempted = possible && computeIsReceptionAttempted(listening, rx, part, interference);
        Acquisition estimate;
        auto bytes = attempted ? decode(rx, interference, estimate) : std::vector<uint8_t>{};
        return new JanusDecision(rx, possible, attempted, std::move(bytes), estimate);
    }

    const IReceptionResult *computeReceptionResult(const IListening *listening, const IReception *rx,
            const IInterference *interference, const ISnir *snir, const std::vector<const IReceptionDecision *> *decisions) const override
    {
        auto base = GenericReceiver::computeReceptionResult(listening, rx, interference, snir, decisions);
        auto decision = dynamic_cast<const JanusDecision *>(decisions->at(0));
        if (!decision || !decision->isReceptionSuccessful())
            return base;
        // A unique path supplies the received bytes. The MAC still verifies
        // both CRCs. Keep a failed cargo block distinct from a short frame.
        auto packet = base->getPacket()->dup();
        if (acquire || sampleDecoding) {
            auto indication = packet->addTagIfAbsent<janus::JanusAcquisitionInd>();
            indication->setFrequencyScale(decision->acquisition.scale);
            indication->setMatchedChips(decision->acquisition.hits);
        }
        auto bytes = decision->decoded;
        if (packet->getDataLength() > B(8) && packet->findTag<PacketProtocolTag>() &&
                packet->getTag<PacketProtocolTag>()->getProtocol() == &janus::janusToneProtocol) {
            bytes = janus::encodeJanusTones(bytes);
            bytes.resize(packet->getDataLength().get<B>(), 255);
        }
        packet->eraseAll();
        packet->insertAtBack(makeShared<BytesChunk>(bytes));
        auto copy = new std::vector<const IReceptionDecision *>(*decisions);
        delete base;
        return new ReceptionResult(rx, copy, packet);
    }
};

Define_Module(JanusReceiver);

} // namespace inet::physicallayer
