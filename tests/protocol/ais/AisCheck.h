// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <omnetpp.h>

// Keep externally observed protocol comparisons active in optimized fixtures.
#define AIS_CHECK(...) \
    do { \
        if (!(__VA_ARGS__)) \
            throw omnetpp::cRuntimeError("AIS check failed at %s:%d: %s", __FILE__, __LINE__, #__VA_ARGS__); \
    } while (false)
