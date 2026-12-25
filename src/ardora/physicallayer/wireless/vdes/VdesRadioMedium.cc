// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesRadioMedium.h"

#include "inet/common/ModuleAccess.h"

namespace inet::physicallayer {

Define_Module(VdesRadioMedium);

void VdesRadioMedium::initialize(int stage)
{
    RadioMedium::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        getSimulation()->getSystemModule()->subscribe(POST_MODEL_CHANGE, this);
}

void VdesRadioMedium::receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details)
{
    if (signal == POST_MODEL_CHANGE) {
        // Moving or deleting an ancestor can affect several radios at once.
        if (dynamic_cast<cPostModuleReparentNotification *>(value) || dynamic_cast<cPostModuleDeleteNotification *>(value))
            radioNodes.clear();
    }
    else
        RadioMedium::receiveSignal(source, signal, value, details);
}

const cModule *VdesRadioMedium::findRadioNode(const IRadio *radio) const
{
    // Walking the NED hierarchy for every potential receiver and interferer
    // repeats the same property lookups. Cache only the containing node.
    if (!radio)
        return nullptr;
    auto it = radioNodes.find(radio);
    if (it != radioNodes.end())
        return it->second;
    const auto node = findContainingNode(dynamic_cast<const cModule *>(radio));
    radioNodes.emplace(radio, node);
    return node;
}

bool VdesRadioMedium::usesSameEquipment(const IRadio *receiver, const ITransmission *transmission) const
{
    const auto receiverNode = findRadioNode(receiver);
    if (!receiverNode || !receiverNode->hasPar("vdesEquipment") || !receiverNode->par("vdesEquipment").boolValue())
        return false;
    const auto transmitter = getRadio(transmission->getTransmitterRadioId());
    return receiverNode == findRadioNode(transmitter);
}

bool VdesRadioMedium::isPotentialReceiver(const IRadio *receiver, const ITransmission *transmission) const
{
    return !usesSameEquipment(receiver, transmission) && RadioMedium::isPotentialReceiver(receiver, transmission);
}

bool VdesRadioMedium::isInterferingTransmission(const ITransmission *transmission, const IListening *listening) const
{
    return !usesSameEquipment(listening->getReceiverRadio(), transmission) &&
           RadioMedium::isInterferingTransmission(transmission, listening);
}

bool VdesRadioMedium::isInterferingTransmission(const ITransmission *transmission, const IReception *reception) const
{
    return !usesSameEquipment(reception->getReceiverRadio(), transmission) &&
           RadioMedium::isInterferingTransmission(transmission, reception);
}

} // namespace inet::physicallayer
