// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceannavigation/PositionReport.h"
#include "ardora/applications/oceanaccess/OceanPeer.h"
#include "ardora/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/mobility/contract/IMobility.h"

#include <array>
#include <iomanip>
#include <sstream>

namespace inet {

using namespace navigation;

struct MotionSample : cObject {
    Motion measurement;
};

struct NavigationSolution : cObject {
    Point location, sigma;
    double heading, age;
    std::string decision;
};

Register_Class(MotionSample);
Register_Class(NavigationSolution);

class NavigationSensors : public cSimpleModule
{
  private:
    IMobility *mobility = nullptr;
    cMessage *sample = nullptr, *deliver = nullptr;
    simtime_t period, latency;
    MotionSample pending;
    Point previous;

    Point velocity()
    {
        auto v = mobility->getCurrentVelocity();
        return {v.x, v.y, -v.z};
    }

    void initialize() override
    {
        mobility = check_and_cast<IMobility *>(getModuleByPath("^.mobility"));
        period = par("period");
        latency = par("latency");
        if (period <= SIMTIME_ZERO || latency < SIMTIME_ZERO || latency >= period || par("lockReturn").doubleValue() < par("lockLoss").doubleValue())
            throw cRuntimeError("Invalid navigation sampling or bottom lock interval");
        scheduleAt(simTime(), sample = new cMessage("sample"));
        deliver = new cMessage("deliver");
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == deliver) {
            emit(registerSignal("motionSample"), &pending);
            return;
        }
        Point speed = velocity();
        if (simTime() > SIMTIME_ZERO) {
            auto& m = pending.measurement;
            m.stamp = simTime().dbl();
            m.bottomLock = simTime() < SimTime(par("lockLoss")) || simTime() >= SimTime(par("lockReturn"));
            m.depthValid = simTime() != SimTime(par("missingDepth"));
            // Always consume the same draws, including during outages.
            double scale = par("noisy").boolValue() ? 1 : 0;
            auto draw = [&](double sigma) { return scale * normal(0, sigma); };
            m.yawRate = .002 * scale + draw(.001);
            m.compass = draw(.005);
            m.acceleration = (speed - previous) * (1 / period.dbl()) +
                             Point{.004 * scale + draw(.002), draw(.002), draw(.002)};
            m.accelerationSigma = .005 * scale;
            m.dvl = speed + Point{draw(.01), draw(.01), draw(.01)};
            m.dvlSigma = .01 * scale;
            if (!m.bottomLock) {
                m.dvl.y -= par("current").doubleValue();
                m.dvlSigma = std::hypot(m.dvlSigma, par("current").doubleValue());
            }
            m.depth = -mobility->getCurrentPosition().z + draw(.04);
            m.depthSigma = .04 * scale;
            scheduleAfter(latency, deliver);
        }
        previous = speed;
        scheduleAfter(period, sample);
    }

  public:
    ~NavigationSensors() override
    {
        cancelAndDelete(sample);
        cancelAndDelete(deliver);
    }
};

Define_Module(NavigationSensors);

class NavigationPeer : public OceanPeer, public cListener
{
  private:
    using cListener::receiveSignal;
    using cListener::finish;
    struct Observation { double stamp; Range range; };
    std::array<Point, 4> anchors;
    std::vector<Observation> sweep, pending;
    std::vector<uint8_t> first;
    Navigator navigator{{5, 8, 12}, {.25, 0, 0}};
    PositionReport cache{};
    uint64_t sequence = 0;
    int fixes = 0;
    double propagationSigma = 0, rateSigma = 0, turnaround = 0;
    bool sweepValid = false;
    bool pendingValid = false;

    void start() override
    {
        if (id == 2)
            return;
        auto survey = cStringTokenizer(par("survey")).asDoubleVector();
        if (id != 1 || survey.size() != 12)
            throw cRuntimeError("Expected vehicle 1 and four surveyed anchors");
        for (size_t i = 0; i < anchors.size(); ++i)
            anchors[i] = {survey[3*i], survey[3*i+1], survey[3*i+2]};
        propagationSigma = par("propagationSigma");
        rateSigma = par("rateSigma");
        turnaround = par("turnaround");
        if (!finite({propagationSigma, rateSigma, turnaround}) || std::min({propagationSigma, rateSigma, turnaround}) < 0)
            throw cRuntimeError("Invalid ranging uncertainty");
        getModuleByPath("^.endpoint")->subscribe("observationGroup", this);
        getModuleByPath("^.sensors")->subscribe("motionSample", this);
    }

    void receiveRange(const SyntheticRangeObservationGroup& group)
    {
        for (const auto& r : group.getObservations()) {
            if (r.referenceId.size() != 1 || r.referenceId.front() < 'a' || r.referenceId.front() > 'd')
                throw cRuntimeError("Unknown navigation anchor");
            size_t i = r.referenceId.front() - 'a';
            if (!i) {
                sweep.clear();
                sweepValid = true;
            }
            // ConstantSpeedPropagation freezes the moving receiver at
            // reply departure. Remove half the estimated inbound flight
            // time from the endpoint's arrival-based midpoint.
            double stamp = group.getObservationTime().dbl() - r.valueM / 3000;
            // The two clocks can each contribute an error during turnaround.
            double clockSigma = rateSigma * (r.valueM + 1500 * turnaround);
            double sigma = std::hypot(1500 * propagationSigma, clockSigma, .001);
            double meters = r.valueM + 1500 * propagationSigma * normal(0, 1);
            EV_INFO << std::setprecision(16) << "RANGE " << simTime() << " " << i << " " << stamp << " " << r.valid << " "
                    << r.valueM << " " << meters << " " << sigma << endl;
            sweepValid &= r.valid && i == sweep.size();
            sweep.push_back({stamp, {anchors.at(i), meters, sigma}});
            if (i == anchors.size() - 1) {
                pending.swap(sweep);
                pendingValid = sweepValid;
            }
        }
    }

    void sendReport(const std::vector<uint8_t>& bytes)
    {
        auto packet = new Packet("position");
        packet->insertAtBack(makeShared<BytesChunk>(bytes));
        packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
        socket.sendTo(packet, Ipv4Address::ALLONES_ADDRESS, 5980);
        ++sent;
    }

    void correct(const Motion& m)
    {
        std::vector<Observation> batch;
        batch.swap(pending);
        if (!pendingValid || !m.depthValid)
            return;
        double stamp = batch.front().stamp;
        // Transport all anchors into the frame of the oldest observation
        // using only estimated velocity. Each sweep contributes at most once.
        std::vector<Range> ranges;
        for (const auto& obs : batch) {
            Range r = obs.range;
            r.anchor = r.anchor - navigator.speed() * (obs.stamp - stamp);
            r.sigma = std::hypot(r.sigma, m.dvlSigma * (m.stamp - stamp));
            ranges.push_back(r);
        }
        double depth = m.depth - navigator.speed().z * (m.stamp - stamp);
        Fix fix = solve(ranges, depth, m.depthSigma);
        if (!navigator.correct(m.stamp, stamp, ++sequence, fix))
            return;
        ++fixes;
        auto s = navigator.sigma();
        PositionReport report{id, sequence, stamp, navigator.projectTo(simTime().dbl()), {s.x*s.x, s.y*s.y, s.z*s.z}};
        auto bytes = report.encode();
        sendReport(bytes);
        if (first.empty()) {
            first = bytes;
            at(1, simTime() + SimTime(.12));
            at(2, simTime() + SimTime(6.12));
        }
    }

    void receiveSignal(cComponent *, simsignal_t signal, cObject *obj, cObject *) override
    {
        Enter_Method_Silent();
        if (!active)
            return;
        if (signal == registerSignal("observationGroup")) {
            receiveRange(*check_and_cast<SyntheticRangeObservationGroup *>(obj));
            return;
        }
        auto& m = check_and_cast<MotionSample *>(obj)->measurement;
        if (!navigator.advance(m, par("useDvl"), par("useDepth")))
            throw cRuntimeError("Invalid motion observation");
        if (!pending.empty() && par("useRanges").boolValue() && pending.back().stamp <= m.stamp)
            correct(m);
        NavigationSolution solution;
        solution.location = navigator.projectTo(simTime().dbl());
        solution.sigma = navigator.sigma();
        solution.heading = navigator.heading();
        solution.age = navigator.age(simTime().dbl());
        solution.decision = navigator.clearance(simTime().dbl(), {13, 8, 12}, par("captureRadius"), .3, solution.heading);
        EV_INFO << std::setprecision(16) << "MOTION " << m.stamp << " " << m.bottomLock << " " << m.depthValid << " " << m.dvl.y << " "
                << navigator.speed().y << " " << navigator.accelerationBias().x << " " << navigator.rateBias() << endl;
        emit(registerSignal("solution"), &solution);
    }

    void tick(int) override { sendReport(first); }
    void accept(const Frame&) override {}

    void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owner(packet);
        PositionReport report{};
        auto bytes = packet->peekDataAsBytes()->getBytes();
        if (!report.decode(bytes) || report.origin != 1) {
            ++malformed;
            return;
        }
        ++received;
        auto result = acceptReport(cache, id, simTime().dbl(), report);
        EV_INFO << std::setprecision(16) << "SHARE " << simTime() << " " << int(id) << " " << report.origin << " " << report.sequence
                << " " << report.stamp << " " << result << " " << report.location.x << " " << report.variance.x << endl;
        if (result == "accepted")
            sendReport(bytes);
    }

    void finish() override
    {
        recordScalar("fixes", fixes);
        OceanPeer::finish();
    }
};

Define_Module(NavigationPeer);

class NavigationScorer : public cSimpleModule, public cListener
{
  private:
    using cListener::receiveSignal;
    IMobility *mobility = nullptr;

    void initialize() override
    {
        mobility = check_and_cast<IMobility *>(getModuleByPath("^.mobility"));
        getModuleByPath("^.app[0]")->subscribe("solution", this);
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *obj, cObject *) override
    {
        auto solution = check_and_cast<NavigationSolution *>(obj);
        auto p = mobility->getCurrentPosition();
        Point truth{p.x + par("hiddenOffset").doubleValue(), p.y, -p.z};
        bool capture = distance(truth, {13, 8, 12}) <= par("captureRadius").doubleValue();
        auto q = solution->location, s = solution->sigma;
        EV_INFO << std::setprecision(16) << "SCORE " << simTime() << " " << q.x << " " << q.y << " " << q.z << " "
                << s.x << " " << s.y << " " << s.z << " " << solution->heading << " " << solution->age
                << " " << solution->decision << " " << truth.x << " " << truth.y << " " << truth.z << " " << capture << endl;
    }
};

Define_Module(NavigationScorer);

} // namespace inet
