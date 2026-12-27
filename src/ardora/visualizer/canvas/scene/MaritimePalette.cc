// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/INETDefs.h"

#ifdef ARDORA_WITH_QTENV
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtGui/QPaintEvent>
#include <QtWidgets/QApplication>
#include <QtGui/QActionGroup>
#include <QtWidgets/QMenu>
#include "qtenv/graphicsitems.h"
#include "qtenv/mainwindow.h"
#include "qtenv/modulecanvasviewer.h"
#include "qtenv/moduleinspector.h"

namespace inet {
namespace visualizer {
namespace {

using Color = cFigure::Color;
using Rectangle = cFigure::Rectangle;

struct Palette {
    const char *name;
    const char *shore;
    const char *sea;
    const char *sky;
    const char *waterline;
    const char *water[3];
};

// Sample the designer's hue-preserving gradient at 0%, 50% and 100%.
// The two light palettes use 80% contrast and the dark ones use 100%.
const Palette palettes[] = {
    {"Mar de Ardora", "#3F4E5A", "#155169", "#0C192C", "#52ECD8", {"#1E5066", "#0C2E43", "#030A13"}},
    {"Ría Atlantic", "#E9E3D3", "#75B6D3", "#F3F8FC", "#1A5B76", {"#BADDF0", "#9BC8E1", "#476475"}},
    {"Nautical Chart", "#F2ECDC", "#A2C4D4", "#FAFBF7", "#35586C", {"#D9E8F0", "#BDD5E2", "#5A6C76"}},
    {"Twilight Horizon", "#55526E", "#2B5280", "#2B3659", "#A6D6FA", {"#30547D", "#1A3459", "#080E1C"}},
};

constexpr auto preference = "ardora/palette";
const auto& defaultPalette = palettes[1]; // Ría Atlantic

struct IconStyle {
    const char *name;
    const char *prefix;
};

const IconStyle iconStyles[] = {
    {"Detailed 3D", "ardora/detailed/"},
    {"Vector 3D", "ardora/vector/"},
    {"Flat", "ardora/flat/"},
};

constexpr auto iconStylePreference = "ardora/iconStyle";
const auto& defaultIconStyle = iconStyles[0]; // Detailed 3D

// Match the designer's relative luminance thresholds in linear sRGB.
QColor labelColor(Color background)
{
    auto linear = [](double channel) {
        double v = channel / 255;
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    double luminance = 0.2126 * linear(background.red) + 0.7152 * linear(background.green) + 0.0722 * linear(background.blue);
    if (luminance <= 0.179)
        return Qt::white;
    return luminance > 0.32 ? QColor(16, 53, 80) : QColor(7, 21, 33);
}

// Qtenv owns module names and queue counts. It can recreate them on zoom,
// relayout or a change of inspector. Style only the exposed part of this
// network's canvas, using the label center rather than the module position.
class AdaptiveLabels : public QObject
{
  private:
    cModule *network;
    QColor base;
    std::vector<std::pair<QRectF, QColor>> regions;
    QRectF water;
    std::vector<QColor> depth;

  public:
    AdaptiveLabels(cModule *network, Color background) : network(network), base(labelColor(background)) {}

    void addRegion(const Rectangle& bounds, Color color)
    {
        regions.emplace_back(QRectF(bounds.x, bounds.y, bounds.width, bounds.height), labelColor(color));
    }

    void setWater(const Rectangle& bounds, const cFigure::Pixmap& pixels)
    {
        water = QRectF(bounds.x, bounds.y, bounds.width, bounds.height);
        for (int y = 0; y < pixels.getHeight(); ++y)
            depth.push_back(labelColor(pixels.getColor(0, y)));
    }

    QColor colorAt(QPointF point) const
    {
        if (water.contains(point)) {
            double fraction = (point.y() - water.top()) / water.height();
            return depth.at(std::lround(fraction * (depth.size() - 1)));
        }
        for (const auto& region : regions)
            if (region.first.contains(point))
                return region.second;
        return base;
    }

    bool eventFilter(QObject *target, QEvent *event) override
    {
        if (event->type() != QEvent::Paint)
            return false;
        auto viewer = qobject_cast<qtenv::ModuleCanvasViewer *>(target->parent());
        if (!viewer || viewer->viewport() != target)
            return false;
        auto inspector = qobject_cast<qtenv::ModuleInspector *>(viewer->parentWidget());
        if (!inspector || inspector->getObject() != network)
            return false;
        double zoom = inspector->getZoomFactor();
        for (auto item : viewer->items(static_cast<QPaintEvent *>(event)->rect())) {
            auto label = dynamic_cast<qtenv::OutlinedTextItem *>(item);
            if (!label || !dynamic_cast<qtenv::SubmoduleItem *>(item->parentItem()))
                continue;
            QColor ink = colorAt(label->sceneBoundingRect().center() / zoom);
            QColor halo = ink == Qt::white ? QColor(4, 23, 43, 160) : QColor(255, 255, 255, 140);
            auto pen = label->pen();
            pen.setColor(halo);
            label->setPen(pen);
            label->setBrush(ink);
        }
        return false;
    }
};

std::unique_ptr<AdaptiveLabels> labels;

void drawWater(cCanvas *canvas, const Rectangle& bounds, const Palette& palette)
{
    // One column stretched across the water keeps the gradient continuous
    // across the original NED depth bands, without covering links or labels.
    auto image = check_and_cast_nullable<cPixmapFigure *>(canvas->getFigure("ardoraDepthGradient"));
    if (!image) {
        image = new cPixmapFigure("ardoraDepthGradient");
        image->setAnchor(cFigure::ANCHOR_NW);
        image->setZIndex(-2.5);
        image->setInterpolation(cFigure::INTERPOLATION_BEST);
        canvas->addFigure(image);
    }
    image->setPosition({bounds.x, bounds.y});
    image->setSize(bounds.width, bounds.height);
    cFigure::Pixmap pixels(1, 257);
    for (int half = 0; half < 2; ++half) {
        Color from(palette.water[half]), to(palette.water[half + 1]);
        for (int i = 0; i <= 128; ++i) {
            auto mix = [i](int a, int b) { return (a * (128 - i) + b * i + 64) / 128; };
            pixels.setPixel(0, half * 128 + i, Color(mix(from.red, to.red), mix(from.green, to.green), mix(from.blue, to.blue)));
        }
    }
    image->setPixmap(pixels);
    labels->setWater(bounds, pixels);
}

bool applyPalette(cModule *network, const Palette& palette)
{
    labels.reset();
    if (!network)
        return false;
    auto type = network->getNedTypeName();
    if (!opp_stringbeginswith(type, "ardora.examples.") && !opp_stringbeginswith(type, "ardora.showcases.") &&
        !opp_stringbeginswith(type, "ardora.tutorials."))
        return false;
    auto canvas = network->getCanvas();
    auto& display = network->getDisplayString();
    if (canvas->getFigure("chart") || canvas->getFigure("mapCredit") || canvas->getFigure("maritime") || *display.getTagArg("bgi", 0))
        return false;

    // The scenario NEDs use named figures for geographical regions.
    // Leave custom maps, foreground annotations and inner modules alone.
    auto background = canvas->getFigure("horizon") ? palette.sky : palette.sea;
    labels = std::make_unique<AdaptiveLabels>(network, background);
    Rectangle water;
    // SurveyMission supplies the upper water via bgb and only draws the lower band.
    if (auto lower = dynamic_cast<cRectangleFigure *>(canvas->getFigure("waterDeep")); lower && !canvas->getFigure("sky")) {
        const auto& bounds = lower->getBounds();
        water = {bounds.x, 0, bounds.width, bounds.y + bounds.height};
    }
    for (int i = 0; i < canvas->getNumFigures(); ++i) {
        auto figure = canvas->getFigure(i);
        std::string_view name = figure->getName();
        if (auto rect = dynamic_cast<cRectangleFigure *>(figure)) {
            if (name == "sky" || name == "airBand" || name == "spaceBand")
                rect->setFillColor(palette.sky);
            else if (name == "land" || name == "shoreLand" || name == "shoreBand" || name == "seabed")
                rect->setFillColor(palette.shore);
            else if (name == "ocean" || name == "sea" || (name == "oceanBand" && canvas->getFigure("spaceBand") && !canvas->getFigure("airBand")))
                rect->setFillColor(palette.sea);
            else if (name == "water" || name == "oceanBand" || name == "waterUpper" || name == "waterLower" ||
                     name == "waterShallow" || name == "waterMid" || name == "waterDeep") {
                const auto& bounds = rect->getBounds();
                if (water.width == 0)
                    water = bounds;
                else {
                    double bottom = std::max(water.y + water.height, bounds.y + bounds.height);
                    water.y = std::min(water.y, bounds.y);
                    water.height = bottom - water.y;
                }
                rect->setVisible(false);
                continue;
            }
            else
                continue;
            labels->addRegion(rect->getBounds(), rect->getFillColor());
        }
        else if (auto line = dynamic_cast<cAbstractLineFigure *>(figure)) {
            if (name == "waterline" || name == "surfaceLine" || name == "coastLine" || name == "coastline" || name == "horizon")
                line->setLineColor(palette.waterline);
        }
    }
    if (water.width > 0)
        drawWater(canvas, water, palette);
    display.setTagArg("bgb", 2, background);
    for (int i = 0; i < canvas->getNumFigures(); ++i) {
        if (auto text = dynamic_cast<cTextFigure *>(canvas->getFigure(i))) {
            if (opp_stringendswith(text->getName(), "Label") || text->isName("description")) {
                auto pos = text->getPosition();
                auto ink = labels->colorAt({pos.x, pos.y});
                text->setColor(Color(ink.red(), ink.green(), ink.blue()));
            }
        }
    }
    qApp->installEventFilter(labels.get());
    return true;
}

bool applyIconStyle(cModule *module, const IconStyle& style)
{
    if (!module)
        return false;
    bool hasSwitchable = false;
    auto& display = module->getDisplayString();
    const char *icon = display.getTagArg("i", 0);
    if (icon && *icon) {
        const char *name = nullptr;
        for (const auto& candidate : iconStyles) {
            if (opp_stringbeginswith(icon, candidate.prefix)) {
                name = icon + std::strlen(candidate.prefix);
                break;
            }
        }
        if (name && *name) {
            hasSwitchable = true;
            std::string updated = std::string(style.prefix) + name;
            if (updated != icon)
                display.setTagArg("i", 0, updated.c_str());
        }
    }
    for (cModule::SubmoduleIterator it(module); !it.end(); ++it)
        if (applyIconStyle(*it, style))
            hasSwitchable = true;
    return hasSwitchable;
}

void setupPalette()
{
    auto env = qtenv::getQtenv();
    if (!env || !env->getMainWindow())
        return;
    // Qtenv initially aligns the compound module to the upper left. Wait for
    // the embedded inspector to finish restoring its zoom and scene bounds.
    auto network = getSimulation()->getSystemModule();
    // Some showcases reuse a network declared in the examples tree.
    auto ini = QFileInfo(getEnvir()->getConfigEx()->getVariable(CFGVAR_INIFILE)).absoluteFilePath();
    if (network && (opp_stringbeginswith(network->getNedTypeName(), "ardora.showcases.") ||
                    (opp_stringbeginswith(network->getNedTypeName(), "ardora.examples.") && ini.contains("/showcases/")))) {
        auto window = env->getMainWindow();
        QTimer::singleShot(0, window, [window, network]() {
            for (auto viewer : window->findChildren<qtenv::ModuleCanvasViewer *>()) {
                auto inspector = qobject_cast<qtenv::ModuleInspector *>(viewer->parentWidget());
                if (inspector && inspector->getObject() == network && inspector->getZoomFactor() == 1)
                    viewer->centerOn(viewer->sceneRect().center());
            }
        });
    }
    auto view = env->getMainWindow()->findChild<QMenu *>("menuView");
    if (!view)
        return;
    auto setupMenu = [view, env](const char *id, const char *caption, const char *key,
                                 const auto& entries, const auto& fallback, auto apply) {
        auto menu = view->findChild<QMenu *>(id);
        auto selected = env->getPref(key).toString();
        auto current = &fallback;
        for (const auto& entry : entries)
            if (selected == QString::fromUtf8(entry.name))
                current = &entry;
        if (!menu) {
            menu = view->addMenu(caption);
            menu->setObjectName(id);
            auto group = new QActionGroup(menu);
            for (const auto& entry : entries) {
                auto action = menu->addAction(QString::fromUtf8(entry.name));
                action->setCheckable(true);
                group->addAction(action);
                QObject::connect(action, &QAction::triggered, menu, [env, key, apply, entry]() {
                    env->setPref(key, QString::fromUtf8(entry.name));
                    apply(getSimulation()->getSystemModule(), entry);
                    env->callRefreshInspectors();
                });
            }
        }
        for (auto action : menu->actions())
            action->setChecked(action->text() == QString::fromUtf8(current->name));
        menu->setEnabled(apply(getSimulation()->getSystemModule(), *current));
    };
    setupMenu("ardoraPalette", "ARDORA palette", preference, palettes, defaultPalette, applyPalette);
    setupMenu("ardoraIconStyle", "ARDORA icon style", iconStylePreference, iconStyles, defaultIconStyle, applyIconStyle);
}

EXECUTE_ON_SIMULATION_LIFECYCLE_EVENT(LF_POST_NETWORK_INITIALIZE, setupPalette());
EXECUTE_ON_SIMULATION_LIFECYCLE_EVENT(LF_PRE_NETWORK_DELETE, labels.reset());

} // namespace
} // namespace visualizer
} // namespace inet
#endif
