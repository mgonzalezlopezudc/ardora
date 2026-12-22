// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

// Keep protocol expectations active in both optimized and debug fixtures.
#define JANUS_CHECK(...) \
    do { \
        if (!(__VA_ARGS__)) \
            throw omnetpp::cRuntimeError("JANUS check failed at line %d: %s", __LINE__, #__VA_ARGS__); \
    } while (false)
