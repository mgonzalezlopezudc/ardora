// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_SERVICEXML_H
#define __ARDORA_SERVICEXML_H

#include <charconv>
#include <filesystem>
#include <fstream>

#include "ardora/linklayer/vdes/ter/VdeTerUnsignedSegment.h"

namespace inet::vdes::ter::service {

inline std::string requiredAttribute(cXMLElement *element, const char *name)
{
    auto value = element->getAttribute(name);
    if (!value || !*value)
        throw cRuntimeError("Expected attribute %s on %s", name, element->getTagName());
    return value;
}

inline uint32_t positiveNumber(const std::string& value)
{
    uint32_t number;
    const auto end = value.data() + value.size();
    auto result = std::from_chars(value.data(), end, number);
    if (result.ec != std::errc() || result.ptr != end || number == 0)
        throw cRuntimeError("Invalid positive identifier: %s", value.c_str());
    return number;
}

inline cXMLElement *child(cXMLElement *parent, const char *name)
{
    auto children = parent->getChildrenByTagName(name);
    if (children.size() != 1)
        throw cRuntimeError("Expected one %s under %s", name, parent->getTagName());
    return children.front();
}

inline std::string field(cXMLElement *parent, const char *name)
{
    auto text = child(parent, name)->getNodeValue();
    if (!text || !*text)
        throw cRuntimeError("Empty field %s", name);
    return text;
}

inline std::string segmentPath(const cPar& parameter, const std::string& file)
{
    return (std::filesystem::path(parameter.getBaseDirectory()) / file).string();
}

inline std::vector<uint8_t> readSegment(const std::string& file)
{
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    auto count = input.tellg();
    if (count < 1 || count > VdeTerUnsignedSegment::MAX_PAYLOAD_BYTES)
        throw cRuntimeError("Cannot read %s as a 1..65535 byte VDE segment", file.c_str());
    std::vector<uint8_t> data(count);
    input.seekg(0);
    if (!input.read(reinterpret_cast<char *>(data.data()), count))
        throw cRuntimeError("Short read of %s", file.c_str());
    return data;
}

inline cXMLElement *readDocument(cEnvir *environment, const std::string& xml)
{
    if (xml.empty() || xml.find('\0') != std::string::npos || xml.find("<!DOCTYPE") != std::string::npos)
        throw cRuntimeError("Expected exercise XML without NUL or a document type");
    return environment->getParsedXMLString(xml.c_str());
}

} // namespace inet::vdes::ter::service

#endif
