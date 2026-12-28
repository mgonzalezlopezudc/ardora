// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/common/geometry/common/Wgs84.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet::visualizer {

class TrackDepthObserver : public SimpleModule
{
  private:
    IMobility *mobility = nullptr;
    cMessage *timer = nullptr;
    simsignal_t depthSignal;
    simtime_t duration;
    int nx = 0, ny = 0;
    double originX, originY, dx, dy, anchorX, anchorY, scale, maxDepth = 0;
    std::vector<double> depths;
    std::vector<double> history;
    cGroupFigure *overlay = nullptr;
    cTextFigure *reading = nullptr;
    cPolylineFigure *profile = nullptr;
    std::string datum;

    static double mercatorY(double latitude)
    {
        double e = std::sqrt(wgs84::ECCENTRICITY_SQUARED);
        double s = std::sin(latitude);
        return wgs84::SEMI_MAJOR_AXIS * (std::log(std::tan(M_PI / 4 + latitude / 2)) - e / 2 * std::log((1 + e * s) / (1 - e * s)));
    }

    cTextFigure *label(double x, double y, const char *text, int size, const char *color)
    {
        auto figure = new cTextFigure();
        figure->setAnchor(cFigure::ANCHOR_W);
        figure->setPosition({x, y});
        figure->setFont({"DejaVu Sans", size, cFigure::FONT_BOLD});
        figure->setColor(cFigure::Color(color));
        figure->setText(text);
        overlay->addFigure(figure);
        return figure;
    }

    void loadGrid()
    {
        auto manifest = check_and_cast<cValueMap *>(par("manifest").objectValue());
        auto anchor = check_and_cast<cValueMap *>(manifest->get("anchor").objectValue());
        originX = manifest->get("originX").doubleValue();
        originY = manifest->get("originY").doubleValue();
        dx = manifest->get("dx").doubleValue();
        dy = manifest->get("dy").doubleValue();
        auto columns = manifest->get("nx").intValue();
        auto rows = manifest->get("ny").intValue();
        if (columns <= 0 || rows <= 0 || columns > 100000 || rows > 100000 || columns * rows > 100000000 ||
            !std::isfinite(originX) || !std::isfinite(originY) || !std::isfinite(dx) || !std::isfinite(dy) || dx <= 0 || dy <= 0 || std::abs(dx - dy) > dx * 1e-9)
            throw cRuntimeError("Invalid bathymetry dimensions or spacing");
        nx = columns;
        ny = rows;
        double lat = anchor->get("latitudeDeg").doubleValue() * M_PI / 180;
        double lon = anchor->get("longitudeDeg").doubleValue() * M_PI / 180;
        if (!std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) >= M_PI / 2 || std::abs(lon) > M_PI)
            throw cRuntimeError("Invalid bathymetry anchor");
        anchorX = wgs84::SEMI_MAJOR_AXIS * lon;
        anchorY = mercatorY(lat);
        scale = std::cos(lat) / std::sqrt(1 - wgs84::ECCENTRICITY_SQUARED * std::sin(lat) * std::sin(lat));
        datum = manifest->get("verticalDatum").stringValue();
        std::string nodata = manifest->get("nodata").stringValue();
        if (datum.empty() || nodata.empty() || manifest->get("units").stdstringValue() != "m" ||
            manifest->get("surfaceZ").doubleValue() != 0)
            throw cRuntimeError("Expected bathymetry in metres with surfaceZ=0, a vertical datum and a nodata marker");
        std::istringstream input(par("depthData").stdstringValue());
        std::string line;
        for (int row = 0; row < ny; row++) {
            if (!std::getline(input, line))
                throw cRuntimeError("Bathymetry CSV has too few rows");
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            std::istringstream values(line);
            std::string cell;
            for (int column = 0; column < nx; column++) {
                if (!std::getline(values, cell, ','))
                    throw cRuntimeError("Bathymetry CSV row %d has too few columns", row);
                auto first = cell.find_first_not_of(" \t\r");
                auto last = cell.find_last_not_of(" \t\r");
                cell = first == std::string::npos ? "" : cell.substr(first, last - first + 1);
                if (cell == nodata || cell == "land" || cell == "LAND")
                    depths.push_back(std::numeric_limits<double>::quiet_NaN());
                else {
                    char *end = nullptr;
                    double value = std::strtod(cell.c_str(), &end);
                    if (cell.empty() || *end != '\0' || !std::isfinite(value) || value <= 0)
                        throw cRuntimeError("Invalid bathymetry cell at row %d column %d", row, column);
                    depths.push_back(value);
                    maxDepth = std::max(maxDepth, value);
                }
            }
            if ((!line.empty() && line.back() == ',') || std::getline(values, cell, ','))
                throw cRuntimeError("Bathymetry CSV row %d has too many columns", row);
        }
        if (std::getline(input, line))
            throw cRuntimeError("Bathymetry CSV has too many rows");
    }

    void sample()
    {
        auto point = mobility->getCurrentPosition();
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) || point.length() < wgs84::SEMI_MINOR_AXIS / 2)
            throw cRuntimeError("Mobility position is not a valid WGS84 ECEF position");
        auto geo = wgs84::ecefToGeodetic(point);
        double lat = geo.latitude.get() * M_PI / 180;
        double lon = geo.longitude.get() * M_PI / 180;
        if (!std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) >= M_PI / 2)
            throw cRuntimeError("Mobility position cannot be projected to Mercator");
        double x = (wgs84::SEMI_MAJOR_AXIS * lon - anchorX) * scale;
        double y = (anchorY - mercatorY(lat)) * scale;
        double col = (x - (originX - dx / 2)) / dx;
        double row = (y - (originY - dy / 2)) / dy;
        if (!std::isfinite(col) || !std::isfinite(row) || col < 0 || row < 0 || col >= nx || row >= ny)
            throw cRuntimeError("Mobility position is outside the bathymetry grid at t=%s", simTime().str().c_str());
        double depth = depths[static_cast<int>(row) * nx + static_cast<int>(col)];
        if (!std::isfinite(depth))
            throw cRuntimeError("Mobility position is in a land or nodata cell at t=%s", simTime().str().c_str());
        emit(depthSignal, depth);
        if (overlay) {
            reading->setText(opp_stringf("%.1f m below %s", depth, datum.find("SRVH") != std::string::npos ? "SRVH" : "datum").c_str());
            history.push_back(depth);
            if (history.size() > 320)
                history.erase(history.begin());
            profile->setNumPoints(0);
            for (size_t i = 0; i < history.size(); i++)
                profile->addPoint({458.0 + (320 - history.size()) + i, 82.0 + 51.0 * history[i] / maxDepth});
        }
    }

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage != INITSTAGE_LAST)
            return;
        mobility = check_and_cast<IMobility *>(getModuleByPath(par("mobilityModule").stringValue()));
        duration = par("duration");
        if (duration <= SIMTIME_ZERO)
            throw cRuntimeError("duration must be positive");
        loadGrid();
        depthSignal = registerSignal("bottomDepth");
        if (getEnvir()->isGUI()) {
            overlay = new cGroupFigure("trackDepth");
            overlay->setZIndex(2);
            getParentModule()->getCanvas()->addFigure(overlay);
            auto panel = new cRectangleFigure();
            panel->setBounds({420, 12, 380, 148});
            panel->setCornerRadius(7);
            panel->setOutlined(false);
            panel->setFilled(true);
            panel->setFillColor(cFigure::Color("#082238"));
            panel->setFillOpacity(0.95);
            overlay->addFigure(panel);
            label(432, 29, "SEABED DEPTH", 11, "#77e6ef");
            reading = label(432, 52, "Waiting for depth", 9, "#ffffff");
            reading->setTooltip(datum.c_str());
            label(432, 82, "0 m", 8, "#ffffff");
            label(425, 133, opp_stringf("%.0f m", maxDepth).c_str(), 8, "#ffffff");
            label(458, 148, "-319 s", 8, "#ffffff");
            label(754, 148, "now", 8, "#ffffff");
            auto axis = new cLineFigure();
            axis->setStart({458, 137});
            axis->setEnd({777, 137});
            axis->setLineColor(cFigure::Color("#7895a5"));
            overlay->addFigure(axis);
            profile = new cPolylineFigure();
            profile->setLineColor(cFigure::Color("#77e6ef"));
            profile->setLineWidth(2);
            overlay->addFigure(profile);
        }
        timer = new cMessage("depthSample");
        scheduleAt(SIMTIME_ZERO, timer);
    }
    virtual void handleMessage(cMessage *message) override
    {
        if (message != timer)
            throw cRuntimeError("Unexpected message");
        sample();
        if (simTime() + 1 < duration)
            scheduleAt(simTime() + 1, timer);
    }
    virtual void preDelete(cComponent *root) override
    {
        if (overlay) {
            delete getParentModule()->getCanvas()->removeFigure(overlay);
            overlay = nullptr;
        }
        SimpleModule::preDelete(root);
    }
    virtual ~TrackDepthObserver() { cancelAndDelete(timer); }
};

Define_Module(TrackDepthObserver);

} // namespace inet::visualizer
