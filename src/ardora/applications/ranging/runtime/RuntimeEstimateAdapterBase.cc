// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/ranging/runtime/RuntimeEstimateAdapterBase.h"

#include "ardora/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "ardora/applications/underwaterrouting/UnderwaterForwarder.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

const simsignal_t RuntimeEstimateAdapterBase::positionEstimateChangedSignal = registerSignal("positionEstimateChanged");

RuntimeEstimateAdapterBase::~RuntimeEstimateAdapterBase()
{
    unsubscribeAll();
}

void RuntimeEstimateAdapterBase::bindForwarder(const char *adapterPath, const char *liveMode, const char *frame, const char *quantity)
{
    auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getModuleByPath(par("estimatorModule").stringValue()));
    auto forwarder = check_and_cast<UnderwaterForwarder *>(getModuleByPath(par("forwarderModule").stringValue()));
    const auto reversePath = forwarder->par(adapterPath).stdstringValue();
    if (getContainingNode(estimator) != getContainingNode(this) || getContainingNode(forwarder) != getContainingNode(this) ||
        !forwarder->par(liveMode).boolValue() || reversePath.empty() ||
        forwarder->getModuleByPath(reversePath.c_str()) != this ||
        estimator->getFrameId() != forwarder->par(frame).stdstringValue())
        throw cRuntimeError("Invalid runtime %s adapter association or frame", quantity);
    setModules(estimator, forwarder);
}

void RuntimeEstimateAdapterBase::setModules(RuntimeRangePositionEstimator *estimator, UnderwaterForwarder *forwarder)
{
    estimatorId = estimator->getId();
    forwarderId = forwarder->getId();
}

RuntimeRangePositionEstimator *RuntimeEstimateAdapterBase::getEstimator() const
{
    return check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorId));
}

UnderwaterForwarder *RuntimeEstimateAdapterBase::getForwarder() const
{
    return check_and_cast<UnderwaterForwarder *>(getSimulation()->getModule(forwarderId));
}

UnderwaterForwarder *RuntimeEstimateAdapterBase::findForwarder() const
{
    return check_and_cast_nullable<UnderwaterForwarder *>(getSimulation()->getModule(forwarderId));
}

void RuntimeEstimateAdapterBase::unsubscribeEstimator()
{
    auto estimator = getSimulation()->getModule(estimatorId);
    if (estimator && estimator->isSubscribed(positionEstimateChangedSignal, this))
        estimator->unsubscribe(positionEstimateChangedSignal, this);
}

void RuntimeEstimateAdapterBase::preDelete(cComponent *root)
{
    unsubscribeEstimator();
    ApplicationBase::preDelete(root);
}

void RuntimeEstimateAdapterBase::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void RuntimeEstimateAdapterBase::handleStartOperation(LifecycleOperation *)
{
    getEstimator()->subscribe(positionEstimateChangedSignal, this);
    synchronize();
}

void RuntimeEstimateAdapterBase::handleStopOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawEstimate();
}

void RuntimeEstimateAdapterBase::handleCrashOperation(LifecycleOperation *)
{
    unsubscribeEstimator();
    withdrawEstimate();
}

void RuntimeEstimateAdapterBase::receiveSignal(cComponent *source, simsignal_t signal, long revision, cObject *details)
{
    if (signal != positionEstimateChangedSignal || source != getSimulation()->getModule(estimatorId) || !isUp())
        return;
    Enter_Method_Silent();
    synchronize();
}

} // namespace inet
