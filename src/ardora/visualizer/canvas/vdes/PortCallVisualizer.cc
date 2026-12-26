// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisMessage_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/common/geometry/common/Wgs84.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet::visualizer {

class PortCallVisualizer : public SimpleModule, public cListener
{
  private:
    cModule *ship = nullptr;
    cModule *shore = nullptr;
    cGroupFigure *overlay = nullptr;
    cTextFigure *position = nullptr;
    cTextFigure *data = nullptr;
    cTextFigure *ack = nullptr;
    cTextFigure *weather = nullptr;
    cTextFigure *aid = nullptr;
    cPolylineFigure *track = nullptr;
    cLineFigure *link = nullptr;
    simtime_t visibleUntil = 0;
    int fixes = 0;
    bool toShore = true;
    bool showingVde = false;

    cTextFigure *caption(int y, const char *text, const char *color, int size)
    {
        auto label = new cTextFigure();
        label->setAnchor(cFigure::ANCHOR_W);
        label->setPosition({28, double(y)});
        label->setFont({"DejaVu Sans", size, cFigure::FONT_BOLD});
        label->setColor(cFigure::Color(color));
        label->setText(text);
        overlay->addFigure(label);
        return label;
    }

  protected:
    virtual void initialize() override
    {
        SimpleModule::initialize();
        if (!getEnvir()->isGUI())
            return;
        ship = getModuleByPath(par("shipModule"));
        shore = getModuleByPath(par("shoreModule"));
        shore->getModuleByPath(".reporting")->subscribe("reportReceived", this);
        for (auto station : {ship, shore})
            station->getModuleByPath(".terRadio")->subscribe(packetSentToUpperSignal, this);

        overlay = new cGroupFigure("portCall");
        overlay->setZIndex(2);
        auto canvas = getParentModule()->getCanvas();
        canvas->addFigure(overlay);
        canvas->setAnimationSpeed(par("animationSpeed"), this);
        track = new cPolylineFigure("receivedTrack");
        track->setLineColor(cFigure::Color("#075275"));
        track->setLineWidth(2);
        track->setTooltip("Class A positions decoded at shore");
        overlay->addFigure(track);
        link = new cLineFigure("link");
        link->setVisible(false);
        link->setEndArrowhead(cFigure::ARROW_TRIANGLE);
        overlay->addFigure(link);
        auto panel = new cRectangleFigure();
        const bool reports = par("showHarbourReports");
        panel->setBounds({12, 12, 392, reports ? 180.0 : 125.0});
        panel->setCornerRadius(7);
        panel->setOutlined(false);
        panel->setFilled(true);
        panel->setFillColor(cFigure::Color("#082238"));
        panel->setFillOpacity(0.95);
        overlay->addFigure(panel);
        auto name = ship->getModuleByPath(".reporting")->par("vesselName").stdstringValue();
        caption(32, (name + "    /    AIS + VDES").c_str(), "#ffffff", 13);
        position = caption(58, "AIS    Waiting for a position at shore", "#77e6ef", 10);
        data = caption(87, "VDE-TER    Waiting for short data", "#ffcb70", 10);
        ack = caption(114, "No acknowledgement yet", "#ffffff", 9);
        if (reports) {
            weather = caption(140, "Waiting for weather", "#77e6ef", 10);
            aid = caption(166, "Waiting for an aid report", "#ffffff", 10);
            ship->getModuleByPath(".aisApp")->subscribe("weatherReport", this);
            ship->getModuleByPath(".aisApp")->subscribe("aidReport", this);
        }
        if (par("showWarnings").boolValue()) {
            data->setText("S-124    Waiting for a warning");
            ship->getModuleByPath(".terApp")->subscribe("activeWarnings", this);
        }
    }

    void receiveSignal(cComponent *, simsignal_t signal, const char *text, cObject *) override
    {
        auto label = signal == registerSignal("weatherReport") ? weather : aid;
        label->setText(text);
    }

    void receiveSignal(cComponent *, simsignal_t, intval_t count, cObject *) override
    {
        data->setText(opp_stringf("S-124    %lld active    at %.1f s", (long long)count, simTime().dbl()).c_str());
    }

    virtual void preDelete(cComponent *root) override
    {
        if (overlay) {
            auto canvas = getParentModule()->getCanvas();
            canvas->setAnimationSpeed(0, this);
            delete canvas->removeFigure(overlay);
            overlay = nullptr;
        }
        SimpleModule::preDelete(root);
    }

    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        auto packet = check_and_cast<const Packet *>(value);
        auto shipId = ship->par("mmsi").intValue();
        if (signal == packetSentToUpperSignal) {
            // Observe the received wire frame before MAC processing. The
            // application log independently records delivery and completion.
            auto frame = vdes::ter::decodeVdeTerFrame(*packet);
            if (!frame)
                return;
            bool inbound = getContainingNode(check_and_cast<cModule *>(source)) == shore;
            auto shoreId = shore->par("mmsi").intValue();
            if (frame->getSourceId() != (inbound ? shipId : shoreId))
                return;
            auto destination = inbound ? shoreId : shipId;
            if (auto message = dynamicPtrCast<const vdes::ter::VdeTerShortData>(frame)) {
                if (message->getDestinationId() != destination)
                    return;
                auto text = opp_stringf("VDE-TER    %s    %zu bytes", inbound ? "Ship → Shore" : "Shore → Ship",
                        message->getPayloadArraySize());
                data->setText(text.c_str());
                ack->setText(message->getMessageType() == 92 ? "Awaiting acknowledgement" : "Unacknowledged service");
            }
            else if (auto reply = dynamicPtrCast<const vdes::ter::VdeTerAcknowledgment>(frame)) {
                if (reply->getDestinationId() != destination)
                    return;
                auto text = opp_stringf("%s    %s    at %.3f s", (reply->getNackMask(2) & 1) ? "NACK" : "ACK",
                        inbound ? "Ship → Shore" : "Shore → Ship", simTime().dbl());
                ack->setText(text.c_str());
            }
            else
                return;
            showingVde = true;
            toShore = inbound;
            link->setLineColor(cFigure::Color("#db550b"));
            link->setLineWidth(4);
            visibleUntil = simTime() + 8;
            getParentModule()->getCanvas()->holdSimulationFor(0.8);
        }
        else {
            auto report = dynamicPtrCast<const ais::AisClassAPositionReport>(packet->peekAtFront<ais::AisMessage>());
            if (!report || report->getMmsi() != shipId)
                return;
            // Accumulate decoded positions even when Qtenv skips redraws in express mode.
            if (std::abs(report->getLatitude()) > 54000000 || std::abs(report->getLongitude()) > 108000000)
                return;
            GeoCoord fix(deg(report->getLatitude() / 600000.0), deg(report->getLongitude() / 600000.0), m(0));
            auto projection = CanvasProjection::getCanvasProjection(getParentModule()->getCanvas());
            track->addPoint(projection->computeCanvasPoint(wgs84::geodeticToEcef(fix)));
            auto speed = report->getSpeedOverGround();
            std::string knots = speed < 1022 ? opp_stringf("%.1f kn", speed / 10.0) : speed == 1022 ? "≥102.2 kn" : "n/a";
            fixes++;
            auto text = opp_stringf("AIS    %d %s    %s    at %.1f s", fixes, fixes == 1 ? "fix" : "fixes",
                    knots.c_str(), simTime().dbl());
            position->setText(text.c_str());
            if (showingVde && simTime() < visibleUntil)
                return;
            showingVde = false;
            toShore = true;
            link->setLineColor(cFigure::Color("#006e97"));
            link->setLineWidth(2);
            visibleUntil = simTime() + 3;
        }
    }

    virtual void refreshDisplay() const override
    {
        if (!overlay)
            return;
        link->setVisible(simTime() < visibleUntil);
        if (!link->isVisible())
            return;
        auto projection = CanvasProjection::getCanvasProjection(getParentModule()->getCanvas());
        auto point = [projection](cModule *node) {
            auto mobility = check_and_cast<IMobility *>(node->getSubmodule("mobility"));
            return projection->computeCanvasPoint(mobility->getCurrentPosition());
        };
        auto from = point(toShore ? ship : shore);
        auto to = point(toShore ? shore : ship);
        auto offset = (to - from) * (22 / std::max(50.0, (to - from).getLength()));
        link->setStart(from + offset);
        link->setEnd(to - offset);
    }
};

Define_Module(PortCallVisualizer);

} // namespace inet::visualizer
