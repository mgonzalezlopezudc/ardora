// SPDX-License-Identifier: LGPL-3.0-or-later

#include <omnetpp.h>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include "qtenv/graphicsitems.h"
#include "qtenv/modulecanvasviewer.h"
#include "qtenv/moduleinspector.h"

using namespace omnetpp;

namespace {
using Color = cFigure::Color;

void require(bool condition, const char *message)
{
    if (!condition)
        qFatal("Palette check failed: %s", message);
}

qtenv::OutlinedTextItem *findLabel(qtenv::ModuleCanvasViewer *viewer, const QString& name)
{
    for (auto item : viewer->scene()->items()) {
        auto label = dynamic_cast<qtenv::OutlinedTextItem *>(item);
        if (label && label->text() == name && dynamic_cast<qtenv::SubmoduleItem *>(item->parentItem()))
            return label;
    }
    qFatal("Missing module label");
}

void checkLabels(bool dark)
{
    qtenv::ModuleCanvasViewer *viewer = nullptr;
    for (auto window : QApplication::topLevelWidgets())
        if ((viewer = window->findChild<qtenv::ModuleCanvasViewer *>()))
            break;
    require(viewer, "network viewer");
    auto buoy = findLabel(viewer, "buoy");
    auto sensor = findLabel(viewer, "sensor");
    auto color = [viewer](qtenv::OutlinedTextItem *label) {
        viewer->centerOn(label);
        viewer->viewport()->grab();
        return label->brush().color();
    };
    require((color(buoy) == Qt::white) == dark, "upper water label");
    // Place the label center at known depths regardless of font or icon size.
    auto item = sensor->parentItem();
    auto original = item->pos();
    auto zoom = qobject_cast<qtenv::ModuleInspector *>(viewer->parentWidget())->getZoomFactor();
    auto moveTo = [&](double y) {
        item->setY(item->y() + y * zoom - sensor->sceneBoundingRect().center().y());
        return color(sensor);
    };
    require(moveTo(307) == Qt::white, "deep water label");
    require((moveTo(180) == Qt::white) == dark, "moving into shallow water");
    require(moveTo(307) == Qt::white, "returning to deep water");
    item->setPos(original);
}

void checkMenu()
{
    auto network = getSimulation()->getSystemModule();
    auto canvas = network->getCanvas();
    QMenu *menu = nullptr;
    QMenu *styleMenu = nullptr;
    for (auto window : QApplication::topLevelWidgets()) {
        if (!menu)
            menu = window->findChild<QMenu *>("ardoraPalette");
        if (!styleMenu)
            styleMenu = window->findChild<QMenu *>("ardoraIconStyle");
    }
    require(menu && menu->actions().size() == 4, "four choices");
    require(styleMenu && styleMenu->actions().size() == 3, "three icon style choices");
    auto actions = menu->actions();
    auto styleActions = styleMenu->actions();
    if (canvas->getFigure("chart")) {
        require(!menu->isEnabled(), "preserve chart artwork");
        require(styleMenu->isEnabled(), "icon style enabled on charts");
    }
    else if (canvas->getFigure("land")) {
        require(actions.last()->isChecked(), "remember Twilight Horizon across launches");
        require(styleActions.last()->isChecked(), "remember Flat icon style across launches");
        require(Color(network->getDisplayString().getTagArg("bgb", 2)) == Color("#2B5280"), "overhead sea");
        require(check_and_cast<cRectangleFigure *>(canvas->getFigure("land"))->getFillColor() == Color("#55526E"), "shore");
    }
    else if (canvas->getFigure("horizon")) {
        require(Color(network->getDisplayString().getTagArg("bgb", 2)) == Color("#2B3659"), "sky");
        require(check_and_cast<cRectangleFigure *>(canvas->getFigure("sea"))->getFillColor() == Color("#2B5280"), "same sea surface at horizon");
        require(check_and_cast<cPolylineFigure *>(canvas->getFigure("horizon"))->getLineColor() == Color("#A6D6FA"), "horizon");
    }
    else {
        require(menu->isEnabled(), "palette selection enabled");
        require(actions.at(1)->isChecked(), "initial Ría Atlantic selection");
        require(styleMenu->isEnabled(), "icon style selection enabled");
        require(styleActions.at(0)->isChecked(), "initial Detailed 3D icon style selection");
        auto buoy = network->getSubmodule("buoy");
        require(buoy && std::string(buoy->getDisplayString().getTagArg("i", 0)) == "ardora/detailed/buoy", "Detailed 3D buoy icon");
        styleActions[1]->trigger();
        require(styleActions[1]->isChecked(), "Vector 3D icon style selection");
        require(std::string(buoy->getDisplayString().getTagArg("i", 0)) == "ardora/vector/buoy", "Vector 3D buoy icon");
        styleActions[2]->trigger();
        require(styleActions[2]->isChecked(), "Flat icon style selection");
        require(std::string(buoy->getDisplayString().getTagArg("i", 0)) == "ardora/flat/buoy", "Flat buoy icon");
        const char *colors[][3] = {
            {"#1E5066", "#0C2E43", "#030A13"},
            {"#BADDF0", "#9BC8E1", "#476475"},
            {"#D9E8F0", "#BDD5E2", "#5A6C76"},
            {"#30547D", "#1A3459", "#080E1C"},
        };
        auto water = check_and_cast<cPixmapFigure *>(canvas->getFigure("ardoraDepthGradient"));
        require(water->getHeight() == 180 && water->getWidth() == 370, "span both water bands");
        for (int i = 0; i < 4; ++i) {
            actions[i]->trigger();
            require(actions[i]->isChecked(), "selection");
            checkLabels(i == 0 || i == 3);
            for (int j = 0; j < 3; ++j)
                require(water->getPixmap().getColor(0, 128 * j) == Color(colors[i][j]), "gradient stop");
        }
    }
    puts("Palette check passed");
    qApp->quit();
}

class Probe : public cISimulationLifecycleListener
{
    void lifecycleEvent(SimulationLifecycleEventType event, cObject *) override {
        if (event == LF_POST_NETWORK_INITIALIZE)
            QTimer::singleShot(0, checkMenu);
    }
    void listenerRemoved() override { delete this; }
};

EXECUTE_ON_STARTUP(getEnvir()->addLifecycleListener(new Probe));

} // namespace
