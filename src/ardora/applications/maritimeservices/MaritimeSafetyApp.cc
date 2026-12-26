// SPDX-License-Identifier: LGPL-3.0-or-later

#include <set>
#include <tuple>

#include "inet/applications/base/ApplicationBase.h"
#include "ardora/linklayer/vdes/ter/VdeSocket.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "ardora/applications/maritimeservices/ServiceXml.h"

namespace inet::vdes::ter {

using namespace service;

namespace {

// The same warning can arrive from two providers. Its issuing agency and
// series are part of its identity, while the VDE source station is not.
using WarningId = std::tuple<std::string, std::string, uint32_t, uint32_t, uint32_t>;

WarningId identifier(cXMLElement *parent)
{
    auto id = child(parent, "messageSeriesIdentifier");
    return {field(id, "agencyResponsibleForProduction"), field(id, "nameOfSeries"),
            positiveNumber(requiredAttribute(child(id, "warningType"), "code")),
            positiveNumber(field(id, "year")), positiveNumber(field(id, "warningNumber"))};
}

struct Warning {
    WarningId id;
    std::string area;
    std::string published;
    std::string text;
    std::optional<WarningId> cancels;
};

// Narrow exercise profile of S-124 Ed 2.0.0 Table 8-1. Validate input files
// against the IHO XSD offline. Here restrict the accepted shapes further.
Warning readWarning(cXMLElement *dataset)
{
    if (std::string(dataset->getTagName()) != "Dataset" || requiredAttribute(dataset, "xmlns") != "http://www.iho.int/S124/gml/2.0")
        throw cRuntimeError("Expected S-124 dataset with the default S-124 2.0 namespace");
    auto metadata = child(dataset, "S100:DatasetIdentificationInformation");
    if (field(metadata, "S100:productIdentifier") != "S-124" || field(metadata, "S100:productEdition") != "2.0.0")
        throw cRuntimeError("Unsupported product or edition");
    auto members = child(dataset, "members");
    auto header = child(members, "NavwarnPreamble");
    auto link = "#" + requiredAttribute(header, "gml:id");
    Warning result;
    result.id = identifier(header);
    result.area = field(child(child(header, "generalArea"), "locationName"), "text");
    result.published = field(header, "publicationTime");
    if (members->getChildren().size() != 2 || header->getFirstChildWithTag("cancellationDate"))
        throw cRuntimeError("Expected one issue part or one explicit cancellation");
    if (auto references = members->getFirstChildWithTag("References")) {
        if (field(references, "noMessageOnHand") != "false" ||
            requiredAttribute(child(references, "referenceCategory"), "code") != "1" ||
            requiredAttribute(child(references, "theWarning"), "xlink:href") != link ||
            requiredAttribute(child(header, "theReferences"), "xlink:href") != "#" + requiredAttribute(references, "gml:id"))
            throw cRuntimeError("Invalid S-124 cancellation reference");
        result.cancels = identifier(references);
        if (result.id == *result.cancels)
            throw cRuntimeError("A cancellation must reference a previous warning");
    }
    else {
        auto part = child(members, "NavwarnPart");
        if (requiredAttribute(child(part, "header"), "xlink:href") != link)
            throw cRuntimeError("Unlinked S-124 warning part");
        result.text = field(child(child(part, "warningInformation"), "information"), "text");
    }
    return result;
}

const std::string query = "ARDORA GET S124";

} // namespace

class MaritimeSafetyApp : public ApplicationBase, public VdeSocket::Callback, public cListener
{
  private:
    struct Action {
        simtime_t at;
        uint32_t destination;
        std::string file;
    };

    VdeSocket socket;
    cMessage *timer = nullptr;
    std::vector<Action> actions;
    size_t nextAction = 0;
    std::set<WarningId> seen;
    std::set<WarningId> cancelled;
    std::set<WarningId> active;
    simtime_t activeSince;
    simtime_t timeActive;
    int submitted = 0;
    int succeeded = 0;
    int received = 0;
    simtime_t lastIssue;
    simtime_t lastCancellation;
    uint32_t lastProvider = 0;
    int accepted = 0;
    int cancellations = 0;
    int ignored = 0;
    int outside = 0;
    int queries = 0;
    int64_t bytes = 0;
    std::string display;

    void submit(uint32_t destination, const std::string& file, bool expedited = false)
    {
        const simtime_t expiry = simTime() + par("lifetime");
        if (file.empty()) {
            socket.sendShortData(destination, {query.begin(), query.end()}, VDE_SHORT_ACKNOWLEDGED, expiry);
            queries++;
        }
        else {
            auto data = readSegment(file);
            if (expedited)
                socket.sendExpeditedDownlink(destination, data, expiry);
            else
                socket.sendSegment(destination, data, expiry);
            bytes += data.size();
        }
        submitted++;
    }

    void arm()
    {
        while (nextAction < actions.size() && actions[nextAction].at < simTime())
            nextAction++;
        if (nextAction < actions.size())
            scheduleAt(actions[nextAction].at, timer);
    }

  protected:
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            timer = new cMessage("VDE service action");
            if (par("lifetime").doubleValue() <= 0)
                throw cRuntimeError("Expected a positive VDE transfer lifetime");
            for (auto item : par("schedule").xmlValue()->getChildren()) {
                std::string kind = item->getTagName();
                auto at = SimTime::parse(requiredAttribute(item, "at").c_str());
                if (at < SIMTIME_ZERO || (!actions.empty() && at < actions.back().at) || (kind != "request" && kind != "send"))
                    throw cRuntimeError("Expected chronological request or send entries");
                actions.push_back({at, positiveNumber(requiredAttribute(item, "to")),
                                   kind == "send" ? segmentPath(par("schedule"), requiredAttribute(item, "file")) : ""});
            }
        }
    }

    void handleMessageWhenUp(cMessage *message) override
    {
        if (message == timer) {
            const auto& action = actions.at(nextAction++);
            submit(action.destination, action.file);
            arm();
        }
        else
            socket.processMessage(message);
    }

    void handleStartOperation(LifecycleOperation *) override { socket.bind(); }
    void handleStopOperation(LifecycleOperation *) override
    {
        unsubscribeAll();
        cancelEvent(timer);
        socket.destroy();
    }
    void handleCrashOperation(LifecycleOperation *operation) override { handleStopOperation(operation); }

    void socketBound(VdeServiceResult result) override
    {
        if (result != VDE_SUCCESS)
            throw cRuntimeError("Cannot bind terrestrial VDE socket");
        if (par("queryOnHandover").boolValue())
            gate("socketOut")->getPathEndGate()->getOwnerModule()->subscribe("vdeControllerChanged", this);
        arm();
    }

    void socketClosed() override { unsubscribeAll(); }

    using cListener::finish;
    using cListener::receiveSignal;
    void receiveSignal(cComponent *, simsignal_t, intval_t controller, cObject *) override
    {
        Enter_Method_Silent();
        if (!active.empty()) {
            EV_INFO << "S-124 handover query to " << controller << " at " << simTime() << endl;
            submit(controller, {});
        }
    }

    void sendCompleted(uint64_t request, VdeServiceResult result) override
    {
        EV_INFO << "VDE service request " << request << " completed with " << result << endl;
        if (result == VDE_SUCCESS)
            succeeded++;
    }

    void shortDataReceived(const VdeTerShortData& data) override
    {
        if (data.getPayloadArraySize() != query.size() || !*par("latestFile").stringValue())
            return;
        for (size_t i = 0; i < query.size(); ++i)
            if (data.getPayload(i) != query[i])
                return;
        submit(data.getSourceId(), segmentPath(par("latestFile"), par("latestFile").stdstringValue()),
               par("expediteReplies").boolValue());
    }

    void segmentReceived(const VdeTerSegmentData& data) override
    {
        std::string xml(data.getPayloadArraySize(), '\0');
        for (size_t i = 0; i < xml.size(); ++i)
            xml[i] = data.getPayload(i);
        auto warning = readWarning(readDocument(getEnvir(), xml));
        received++;
        auto area = par("area").stdstringValue();
        if (!area.empty() && area != warning.area) {
            outside++;
            return;
        }
        // Keep cancellations even if they arrive before the original issue.
        if (cancelled.count(warning.id) || !seen.insert(warning.id).second) {
            ignored++;
            return;
        }
        if (warning.cancels) {
            cancelled.insert(*warning.cancels);
            if (active.erase(*warning.cancels) && active.empty())
                timeActive += simTime() - activeSince;
            lastCancellation = simTime();
            cancellations++;
        }
        else {
            if (active.empty())
                activeSince = simTime();
            active.insert(warning.id);
            lastIssue = simTime();
            accepted++;
        }
        lastProvider = data.getSourceId();
        emit(registerSignal("activeWarnings"), intval_t(active.size()));
        display = warning.area + " " + warning.published + "\n" + (warning.cancels ? "Cancellation" : warning.text)
                + " (" + std::to_string(active.size()) + " active)";
        EV_INFO << "Accepted S-124 from " << data.getSourceId() << " at " << simTime() << " " << display << endl;
    }

    void refreshDisplay() const override
    {
        ApplicationBase::refreshDisplay();
        getDisplayString().setTagArg("t", 0, display.c_str());
    }

    void finish() override
    {
        recordScalar("requestsSubmitted", submitted);
        recordScalar("requestsSucceeded", succeeded);
        recordScalar("queryCount", queries);
        recordScalar("datasetBytesSubmitted", bytes);
        recordScalar("datasetsReceived", received);
        recordScalar("warningsAccepted", accepted);
        recordScalar("cancellationsAccepted", cancellations);
        recordScalar("warningsActive", active.size());
        for (const auto& [agency, series, type, year, number] : active) {
            EV_INFO << "Active S-124 agency=" << agency << " series=" << series << " type=" << type
                    << " year=" << year << " number=" << number << endl;
        }
        if (accepted)
            recordScalar("lastIssueSeconds", lastIssue.dbl());
        if (cancellations)
            recordScalar("lastCancellationSeconds", lastCancellation.dbl());
        if (lastProvider)
            recordScalar("lastProvider", lastProvider);
        recordScalar("ignoredDatasets", ignored);
        recordScalar("outsideArea", outside);
        recordScalar("secondsWithWarning", (timeActive + (active.empty() ? SIMTIME_ZERO : simTime() - activeSince)).dbl());
        ApplicationBase::finish();
    }

  public:
    ~MaritimeSafetyApp() override
    {
        unsubscribeAll();
        cancelAndDelete(timer);
    }
};

Define_Module(MaritimeSafetyApp);

} // namespace inet::vdes::ter
