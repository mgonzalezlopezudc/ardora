//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "ardora/applications/dtn/BundleContactRouting.h"

#include <algorithm>
#include <limits>
#include <queue>
#include <sstream>
#include <utility>

#include "ardora/applications/dtn/BundleContactTime.h"

namespace inet::dtn {

namespace {

bool validId(const std::string& text)
{
    return !text.empty() && text.size() <= 64 && std::all_of(text.begin(), text.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
               (ch >= '0' && ch <= '9') || ch == '_' || ch == '-';
    });
}

bool canonicalNumber(std::string_view text, bool fractional)
{
    const auto dot = text.find('.');
    if (text.empty() || (dot != std::string_view::npos && !fractional) ||
        (text.size() > 1 && text[0] == '0' && text[1] != '.') ||
        (dot != std::string_view::npos && (dot == 0 || dot + 1 == text.size() ||
          text.size() - dot - 1 > static_cast<size_t>(-SimTime::getScaleExp()))))
        return false;
    return std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || c == '.'; }) &&
           (dot == std::string_view::npos || text.find('.', dot + 1) == std::string_view::npos);
}

} // namespace

std::optional<std::string> BundleContactRouting::nodeForEndpoint(const std::string& endpoint)
{
    auto eid = BundleEncoding::normalizeEndpoint(endpoint, true);
    if (!eid)
        eid = BundleEncoding::normalizeEndpoint(endpoint, false);
    if (!eid)
        return std::nullopt;
    if (eid->compare(0, 4, "ipn:") == 0) {
        const auto dot = eid->find('.', 4);
        if (eid->find('.', dot + 1) != std::string::npos)
            return std::nullopt;
        return eid->substr(0, dot) + ".0";
    }
    return eid->substr(0, eid->find('/', 6) + 1);
}

bool BundleContactRouting::isCanonicalNode(const std::string& node)
{
    if (node.size() > 127)
        return false;
    if (node.compare(0, 4, "ipn:") == 0 && node.size() > 6 && node.substr(node.size() - 2) == ".0") {
        auto number = std::string_view(node).substr(4, node.size() - 6);
        if (!canonicalNumber(number, false))
            return false;
        try {
            const auto n = bundlecontact::parseUnsigned(number, "node ID");
            return n > 0 && n < UINT32_MAX;
        }
        catch (const cRuntimeError&) {
            return false;
        }
    }
    return node.compare(0, 6, "dtn://") == 0 && BundleEncoding::normalizeEndpoint(node, true) == node;
}

std::vector<BundleContactRouting::Contact> BundleContactRouting::parsePlan(const std::string& text)
{
    constexpr const char *header = "contact_id,from_node,to_node,open_s,close_s,rate_bps,owlt_s";
    std::istringstream input(text);
    std::string line;
    if (!std::getline(input, line) || line != header)
        throw cRuntimeError("Invalid contact plan header");
    std::set<std::string> ids, nodes;
    std::vector<Contact> contacts;
    const auto limit = SimTime::getMaxTime().inUnit(SIMTIME_S) < 86400 ? SimTime::getMaxTime() : SimTime(86400);
    while (std::getline(input, line)) {
        if (line.empty() || line.size() > 1024 || contacts.size() == 4096)
            throw cRuntimeError("Invalid contact plan row or contact limit");
        std::vector<std::string> fields;
        size_t start = 0;
        for (;;) {
            const auto comma = line.find(',', start);
            fields.push_back(line.substr(start, comma - start));
            if (comma == std::string::npos)
                break;
            start = comma + 1;
        }
        if (fields.size() != 7 || !validId(fields[0]) || !ids.insert(fields[0]).second ||
            !isCanonicalNode(fields[1]) || !isCanonicalNode(fields[2]) || fields[1] == fields[2] ||
            !canonicalNumber(fields[3], true) || !canonicalNumber(fields[4], true) ||
            !canonicalNumber(fields[5], false) || !canonicalNumber(fields[6], true))
            throw cRuntimeError("Invalid contact plan fields");
        const auto open = bundlecontact::parseSeconds(fields[3]);
        const auto close = bundlecontact::parseSeconds(fields[4]);
        const auto rate = bundlecontact::parseUnsigned(fields[5], "contact rate");
        const auto owlt = bundlecontact::parseSeconds(fields[6]);
        if (open >= close || close > limit || owlt > limit || rate == 0 || rate > 1000000000)
            throw cRuntimeError("Invalid contact plan bounds");
        contacts.push_back({fields[0], fields[1], fields[2], open, close, rate, owlt});
        nodes.insert(fields[1]);
        nodes.insert(fields[2]);
        if (nodes.size() > 256)
            throw cRuntimeError("Contact plan node limit exceeded");
    }
    std::sort(contacts.begin(), contacts.end(), [](const auto& a, const auto& b) {
        return std::tie(a.from, a.open, a.id) < std::tie(b.from, b.open, b.id);
    });
    for (size_t i = 1; i < contacts.size(); ++i)
        if (contacts[i - 1].from == contacts[i].from && contacts[i - 1].close > contacts[i].open)
            throw cRuntimeError("Overlapping transmitting contacts");
    return contacts;
}

std::optional<simtime_t> BundleContactRouting::deadline(uint64_t expiryMs, uint64_t epochOffsetMs, int64_t ticksPerMs)
{
    if (ticksPerMs <= 0 || expiryMs < epochOffsetMs ||
        expiryMs - epochOffsetMs > static_cast<uint64_t>(SimTime::getMaxTime().raw() / ticksPerMs))
        return std::nullopt;
    return SimTime::fromRaw((expiryMs - epochOffsetMs) * ticksPerMs);
}

bool BundleContactRouting::eligible(const BundleDecodeResult& decoded, bool rewritePending)
{
    return decoded.status == BundleDecodeStatus::ACCEPTED && decoded.primary.creationMs != 0 &&
           !decoded.fragment && !decoded.ageBlock && !decoded.hopCountBlock && !decoded.previousNodeBlock &&
           !rewritePending && nodeForEndpoint(decoded.primary.source) && nodeForEndpoint(decoded.primary.destination) &&
           (decoded.primary.reportTo == "dtn:none" || nodeForEndpoint(decoded.primary.reportTo));
}

bool BundleContactRouting::fitsPeer(size_t wireBytes, size_t maxBundleBytes, size_t pathMtu)
{
    constexpr size_t IPV4_UDP_HEADER_BYTES = 28;
    return wireBytes <= maxBundleBytes && pathMtu >= IPV4_UDP_HEADER_BYTES &&
           wireBytes <= pathMtu - IPV4_UDP_HEADER_BYTES;
}

BundleContactRouting::Plan::Plan(std::vector<Contact> contacts) : contacts(std::move(contacts))
{
    for (const auto& contact : this->contacts) {
        nodeIds.emplace(contact.from, 0);
        nodeIds.emplace(contact.to, 0);
    }
    // Numeric queue ties must follow the same lexical order as node names.
    size_t index = 0;
    for (auto& node : nodeIds)
        node.second = index++;
    outgoing.resize(nodeIds.size());
    for (size_t i = 0; i < this->contacts.size(); ++i) {
        const auto& contact = this->contacts[i];
        outgoing[nodeIds.at(contact.from)].push_back({i, nodeIds.at(contact.to)});
    }
}

std::optional<BundleContactRouting::Route> BundleContactRouting::route(
    const std::vector<Contact>& contacts, const std::string& local, const std::string& destination,
    simtime_t now, simtime_t expiry, size_t budgetBytes, const std::map<std::string, simtime_t>& cursors,
    std::optional<simtime_t> pace, const std::set<std::string>& eligibleFirstContacts,
    const std::set<std::string>& withdrawn, const std::string& avoidNode)
{
    return Plan(contacts).route(local, destination, now, expiry, budgetBytes, cursors, pace,
                                eligibleFirstContacts, withdrawn, avoidNode);
}

std::optional<BundleContactRouting::Route> BundleContactRouting::Plan::route(
    const std::string& local, const std::string& destination, simtime_t now, simtime_t expiry,
    size_t budgetBytes, const std::map<std::string, simtime_t>& cursors, std::optional<simtime_t> pace,
    const std::set<std::string>& eligibleFirstContacts, const std::set<std::string>& withdrawn,
    const std::string& avoidNode) const
{
    const auto source = nodeIds.find(local);
    const auto target = nodeIds.find(destination);
    if (!pace || source == target || source == nodeIds.end() || target == nodeIds.end() || now >= expiry)
        return std::nullopt;
    struct Label {
        simtime_t arrival;
        size_t previous;
        size_t contact;
        simtime_t start;
        simtime_t finish;
    };
    std::vector<Label> labels(nodeIds.size(), Label{expiry, 0, 0, SIMTIME_ZERO, SIMTIME_ZERO});
    using QueueEntry = std::pair<simtime_t, size_t>;
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> queue;
    labels[source->second].arrival = now;
    queue.emplace(now, source->second);
    const unsigned __int128 numerator = static_cast<unsigned __int128>(budgetBytes) * 8 * SimTime(1).raw();
    while (!queue.empty()) {
        const auto [at, node] = queue.top();
        queue.pop();
        if (labels[node].arrival != at)
            continue;
        if (node == target->second) {
            // Recover only the winning path, in transmission order.
            std::vector<std::string> onward;
            auto hop = node;
            while (labels[hop].previous != source->second) {
                onward.push_back(contacts[labels[hop].contact].id);
                hop = labels[hop].previous;
            }
            std::reverse(onward.begin(), onward.end());
            const auto& first = labels[hop];
            return Route{contacts[first.contact].id, first.start, first.finish, at, std::move(onward)};
        }
        const bool firstHop = node == source->second;
        for (const auto& edge : outgoing[node]) {
            const auto& contact = contacts[edge.contact];
            if (contact.to == avoidNode || withdrawn.count(contact.id) ||
                (firstHop && !eligibleFirstContacts.count(contact.id)))
                continue;
            auto start = std::max(at, contact.open);
            if (firstHop) {
                start = std::max(start, *pace);
                const auto cursor = cursors.find(contact.id);
                if (cursor != cursors.end())
                    start = std::max(start, cursor->second);
            }
            if (start >= contact.close || contact.rate == 0)
                continue;
            const auto ticks = numerator / contact.rate + (numerator % contact.rate != 0);
            if (ticks > static_cast<unsigned __int128>(SimTime::getMaxTime().raw() - start.raw()))
                continue;
            const auto finish = SimTime::fromRaw(start.raw() + static_cast<int64_t>(ticks));
            if (finish > contact.close || contact.owlt > SimTime::getMaxTime() - finish)
                continue;
            const auto arrival = finish + contact.owlt;
            // Unreached nodes start at expiry, which is an exclusive deadline.
            auto& label = labels[edge.destination];
            if (arrival >= label.arrival)
                continue;
            label = {arrival, node, edge.contact, start, finish};
            queue.emplace(arrival, edge.destination);
        }
    }
    return std::nullopt;
}

} // namespace inet::dtn
