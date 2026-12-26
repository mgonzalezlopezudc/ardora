// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "../protocol/ProtocolCheck.h"
#include "inet/common/lifecycle/LifecycleController.h"
#include "inet/common/lifecycle/ModuleOperations.h"

using namespace inet;

class MissionLifecycleController : public cSimpleModule, public LifecycleController
{
  public:
    void perform(cModule *module, LifecycleOperation *operation)
    {
        Enter_Method("perform");
        LifecycleOperation::StringMap parameters;
        operation->initialize(module, parameters);
        const bool finished = initiateOperation(operation);
        PROTOCOL_CHECK(finished);
    }
};

Define_Module(MissionLifecycleController);
