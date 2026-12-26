// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cmath>
#include <map>
#include <set>
#include <sstream>

#include "inet/applications/base/ApplicationBase.h"
#include "ardora/applications/maritimeservices/ServiceXml.h"
#include "ardora/linklayer/vdes/ter/VdeSocket.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"

namespace inet::vdes::ter {

using namespace service;

namespace {

struct Waypoint {
    double latitude;
    double longitude;
};

struct Route {
    std::string id;
    uint32_t edition;
    std::vector<Waypoint> points;
};

// Read the restricted route document carried by the exercise Upload.
// Collection references determine sailing order independently of file order.
Route readRoute(cXMLElement *upload)
{
    auto dataset = child(upload, "S421:Dataset");
    if (requiredAttribute(dataset, "xmlns:S421") != "http://www.iho.int/S421/gml/cs0/1.0")
        throw cRuntimeError("Unexpected route namespace");
    cXMLElement *route = nullptr;
    std::map<std::string, cXMLElement *> objects;
    for (auto member : dataset->getChildrenByTagName("member")) {
        auto object = member->getFirstChild();
        if (!object || object->getNextSibling() || !objects.emplace("#" + requiredAttribute(object, "gml:id"), object).second)
            throw cRuntimeError("Expected uniquely identified route members");
        if (!strcmp(object->getTagName(), "S421:Route")) {
            if (route)
                throw cRuntimeError("Multiple routes in a single upload");
            route = object;
        }
    }
    if (!route || field(route, "routeFormatVersion") != "1.0")
        throw cRuntimeError("Expected a route in format 1.0");
    auto resolve = [&](cXMLElement *reference, const char *tag) {
        auto it = objects.find(requiredAttribute(reference, "xlink:href"));
        if (it == objects.end() || strcmp(it->second->getTagName(), tag))
            throw cRuntimeError("Unresolved route reference to %s", tag);
        return it->second;
    };
    Route result{field(route, "routeID"), positiveNumber(field(route, "routeEditionNo")), {}};
    auto collection = resolve(child(route, "routeWaypoints"), "S421:RouteWaypoints");
    std::set<uint32_t> ids;
    for (auto reference : collection->getChildrenByTagName("routeWaypoint")) {
        auto waypoint = resolve(reference, "S421:RouteWaypoint");
        auto point = child(child(child(waypoint, "geometry"), "S100:pointProperty"), "S100:Point");
        Waypoint position;
        std::istringstream input(field(point, "gml:pos"));
        std::string extra;
        if (!ids.insert(positiveNumber(field(waypoint, "routeWaypointID"))).second ||
            requiredAttribute(point, "srsName") != "urn:ogc:def:crs:EPSG::4326" ||
            !(input >> position.latitude >> position.longitude) || (input >> extra) ||
            !std::isfinite(position.latitude) || !std::isfinite(position.longitude) ||
            std::abs(position.latitude) > 90 || std::abs(position.longitude) > 180)
            throw cRuntimeError("Invalid route waypoint");
        result.points.push_back(position);
    }
    if (result.points.size() < 2)
        throw cRuntimeError("A route needs at least two waypoints");
    return result;
}

uint32_t uploadId(cXMLElement *upload)
{
    if (strcmp(upload->getTagName(), "Upload") || requiredAttribute(upload, "dataProductType") != "S421")
        throw cRuntimeError("Expected an exercise S421 upload");
    return positiveNumber(requiredAttribute(upload, "id"));
}

} // namespace

class RouteExchangeApp : public ApplicationBase, public VdeSocket::Callback
{
  private:
    VdeSocket socket;
    uint32_t peer = 0;
    cMessage *timer = nullptr;
    struct Upload {
        simtime_t at;
        uint32_t id;
        std::vector<uint8_t> data;
    };
    std::vector<Upload> uploads;
    size_t next = 0;
    std::set<uint32_t> awaitingOpen;
    std::set<uint64_t> sending;
    std::map<std::string, Route> plans;
    int delivered = 0;
    int opened = 0;
    uint32_t lastOpened = 0;
    int malformed = 0;
    int installed = 0;
    int stale = 0;

    void arm()
    {
        while (next < uploads.size() && uploads[next].at < simTime())
            next++;
        if (next < uploads.size())
            scheduleAt(uploads[next].at, timer);
    }

  protected:
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            timer = new cMessage("Upload route");
            auto station = par("peer").intValue();
            if (station <= 0 || station > UINT32_MAX || par("lifetime").doubleValue() <= 0)
                throw cRuntimeError("Expected a VDE peer and positive lifetime");
            peer = station;
            std::set<uint32_t> ids;
            for (auto item : par("uploads").xmlValue()->getChildrenByTagName("upload")) {
                auto at = SimTime::parse(requiredAttribute(item, "at").c_str());
                auto data = readSegment(segmentPath(par("uploads"), requiredAttribute(item, "file")));
                auto id = uploadId(readDocument(getEnvir(), std::string(data.begin(), data.end())));
                if (at < SIMTIME_ZERO || (!uploads.empty() && at < uploads.back().at) || !ids.insert(id).second)
                    throw cRuntimeError("Expected chronological route uploads with unique identifiers");
                uploads.push_back({at, id, std::move(data)});
            }
        }
    }

    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == timer) {
            auto& upload = uploads.at(next++);
            sending.insert(socket.sendSegment(peer, upload.data, simTime() + par("lifetime")));
            awaitingOpen.insert(upload.id);
            arm();
        }
        else
            socket.processMessage(msg);
    }

    void handleStartOperation(LifecycleOperation *) override { socket.bind(); }
    void handleStopOperation(LifecycleOperation *) override { cancelEvent(timer); socket.destroy(); sending.clear(); }
    void handleCrashOperation(LifecycleOperation *operation) override { handleStopOperation(operation); }

    void socketBound(VdeServiceResult result) override
    {
        if (result != VDE_SUCCESS)
            throw cRuntimeError("Cannot bind terrestrial VDE socket");
        arm();
    }

    void socketClosed() override {}

    void sendCompleted(uint64_t request, VdeServiceResult result) override
    {
        if (sending.erase(request) && result == VDE_SUCCESS)
            delivered++;
    }

    void shortDataReceived(const VdeTerShortData& data) override
    {
        if (data.getSourceId() != peer)
            return;
        std::string message;
        for (size_t i = 0; i < data.getPayloadArraySize(); ++i)
            message += char(data.getPayload(i));
        if (message.rfind("OPENED ", 0) != 0)
            return;
        uint32_t id;
        try {
            id = positiveNumber(message.substr(7));
        }
        catch (const cRuntimeError& error) {
            EV_WARN << "Rejected malformed receipt: " << error.what() << endl;
            return;
        }
        if (awaitingOpen.erase(id)) {
            lastOpened = id;
            opened++;
        }
    }

    void segmentReceived(const VdeTerSegmentData& data) override
    {
        if (data.getSourceId() != peer)
            return;
        std::string xml;
        for (size_t i = 0; i < data.getPayloadArraySize(); ++i)
            xml += char(data.getPayload(i));
        // An invalid peer document must leave the previous route intact.
        // Only parse failures are recoverable. Transport errors still propagate.
        uint32_t id;
        Route route;
        try {
            auto root = readDocument(getEnvir(), xml);
            id = uploadId(root);
            route = readRoute(root);
        }
        catch (const cRuntimeError& error) {
            malformed++;
            EV_WARN << "Rejected malformed route upload: " << error.what() << endl;
            return;
        }
        auto it = plans.find(route.id);
        if (it == plans.end() || route.edition > it->second.edition) {
            EV_INFO << "Installed route " << route.id << " edition " << route.edition << endl;
            plans.insert_or_assign(route.id, route);
            installed++;
        }
        else
            stale++;
        // Opened means parsed. It neither activates the route nor grants clearance.
        if (par("acknowledgeOpened").boolValue()) {
            auto message = "OPENED " + std::to_string(id);
            socket.sendShortData(peer, {message.begin(), message.end()}, VDE_SHORT_ACKNOWLEDGED, simTime() + par("lifetime"));
        }
    }

    void finish() override
    {
        recordScalar("uploadsDelivered", delivered);
        recordScalar("uploadsOpened", opened);
        if (opened)
            recordScalar("lastOpenedUploadId", lastOpened);
        recordScalar("malformedUploads", malformed);
        recordScalar("routesInstalled", installed);
        recordScalar("staleRoutes", stale);
        if (plans.size() == 1) {
            auto& route = plans.begin()->second;
            recordScalar("routeEdition", route.edition);
            recordScalar("waypoints", route.points.size());
            recordScalar("originLatitude", route.points.front().latitude);
            recordScalar("originLongitude", route.points.front().longitude);
            recordScalar("destinationLatitude", route.points.back().latitude);
            recordScalar("destinationLongitude", route.points.back().longitude);
        }
        ApplicationBase::finish();
    }

  public:
    ~RouteExchangeApp() override { cancelAndDelete(timer); }
};

Define_Module(RouteExchangeApp);

} // namespace inet::vdes::ter
