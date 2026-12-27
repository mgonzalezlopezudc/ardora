// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/oceanaccess/OceanPeer.h"

#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet {

// Two deterministic cycles exercising wake announcements or reservations.
class LiveAccess : public OceanPeer
{
    enum Timer { REQUEST, DATA_SEND, WAKE, SLEEP, GRANT_TIMEOUT, ACK_TIMEOUT, ANNOUNCE, ANNOUNCE_SLEEP };
    physicallayer::IRadio *radio = nullptr;
    bool reserved = false, awaiting = false, awaitingAck = false, awake = false;
    int accepted = 0, grants = 0, timeouts = 0, acknowledgements = 0, ackTimeouts = 0;
    int cycleGrants = 0, cycle = 0, schedules = 0;
    uint64_t slot = 0, lastWakeNs = 0;
    simtime_t requested;

    void start() override
    {
        reserved = par("reserved").boolValue();
        radio = check_and_cast<physicallayer::IRadio *>(getModuleByPath("^.wlan[0].radio"));
        if (id == 1) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_SLEEP);
            at(WAKE, reserved ? SimTime(1) : SimTime(4490, SIMTIME_MS));
            at(SLEEP, reserved ? SimTime(5) : SimTime(4530, SIMTIME_MS));
            if (!reserved)
                at(ANNOUNCE, SimTime(1));
        }
        else if (reserved)
            at(REQUEST, id == 2 ? SimTime(1100, SIMTIME_MS) : SimTime(1400, SIMTIME_MS));
    }

    void tick(int kind) override
    {
        if (kind == ANNOUNCE) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_TRANSCEIVER);
            // Advertise the upcoming absolute wake time in nanoseconds.
            if (!par("dropSchedule").boolValue())
                transmit(HELLO, 0, (simTime() + SimTime(3490, SIMTIME_MS)).inUnit(SIMTIME_NS));
            at(ANNOUNCE_SLEEP, simTime() + SimTime(30, SIMTIME_MS));
            if (simTime() < 6)
                at(ANNOUNCE, simTime() + 6);
        }
        else if (kind == ANNOUNCE_SLEEP)
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_SLEEP);
        else if (kind == WAKE) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_TRANSCEIVER);
            awake = true;
            cycleGrants = 0;
            if (cycle++ == 0)
                at(WAKE, simTime() + 6);
        }
        else if (kind == SLEEP) {
            radio->setRadioMode(physicallayer::IRadio::RADIO_MODE_SLEEP);
            awake = false;
            if (simTime() < 6)
                at(SLEEP, simTime() + 6);
        }
        else if (kind == REQUEST) {
            awaiting = true;
            requested = simTime();
            transmit(RTS, 1, 1);
            at(GRANT_TIMEOUT, simTime() + 2);
            if (simTime() < 6)
                at(REQUEST, simTime() + 6);
        }
        else if (kind == GRANT_TIMEOUT) {
            if (awaiting) {
                awaiting = false;
                timeouts++;
            }
        }
        else if (kind == ACK_TIMEOUT) {
            if (awaitingAck) {
                awaitingAck = false;
                ackTimeouts++;
            }
        }
        else if (kind == DATA_SEND) {
            if (!reserved || slot) {
                transmit(DATA, 1, reserved ? slot : 1);
                if (reserved) {
                    awaitingAck = true;
                    at(ACK_TIMEOUT, simTime() + 2);
                }
            }
        }
    }

    void accept(const Frame& f) override
    {
        if (!reserved && id != 1 && f.type == HELLO && f.source == 1 && f.a > lastWakeNs) {
            auto wake = SimTime(f.a, SIMTIME_NS);
            auto departure = wake + SimTime(10 + (id == 3 && par("separate").boolValue() ? 15 : 0), SIMTIME_MS)
                             - SimTime(par("propagation"));
            if (departure > simTime()) {
                lastWakeNs = f.a;
                schedules++;
                at(DATA_SEND, departure);
            }
        }
        else if (id == 1 && awake && reserved && f.type == RTS && f.destination == id &&
                 !par("dropGrants").boolValue() && cycleGrants < 2) {
            // The grant's slot number encodes an arrival in the shared cycle.
            transmit(CTS, f.source, ++cycleGrants);
            grants++;
        }
        else if (reserved && id != 1 && awaiting && f.type == CTS && f.source == 1 && f.destination == id) {
            awaiting = false;
            cancel(GRANT_TIMEOUT);
            auto oneWay = (simTime() - requested - SimTime(20, SIMTIME_MS)) / 2;
            auto epoch = requested < 6 ? SimTime(4500, SIMTIME_MS) : SimTime(10500, SIMTIME_MS);
            auto departure = epoch + SimTime((f.a - 1) * 100, SIMTIME_MS) - oneWay;
            if (oneWay >= SIMTIME_ZERO && departure > simTime()) {
                slot = f.a;
                at(DATA_SEND, departure);
            }
        }
        else if (reserved && awaitingAck && f.type == CTS && f.source == 1 && f.destination == id && f.a == slot) {
            awaitingAck = false;
            cancel(ACK_TIMEOUT);
            acknowledgements++;
            slot = 0;
        }
        else if (id == 1 && awake && f.type == DATA && f.destination == id) {
            accepted++;
            // This fixture reuses the addressed CTS wire shape as a data ACK.
            if (reserved && !par("dropAcks").boolValue())
                transmit(CTS, f.source, f.a);
        }
    }

    void finish() override
    {
        recordScalar("accepted", accepted);
        recordScalar("grants", grants);
        recordScalar("timeouts", timeouts);
        recordScalar("acknowledgements", acknowledgements);
        recordScalar("ackTimeouts", ackTimeouts);
        recordScalar("schedules", schedules);
        OceanPeer::finish();
    }
};

Define_Module(LiveAccess);

} // namespace inet
