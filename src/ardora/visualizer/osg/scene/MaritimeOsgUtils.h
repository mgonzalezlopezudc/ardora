// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_MARITIMEOSGUTILS_H
#define __ARDORA_MARITIMEOSGUTILS_H

#include <string>

#include <omnetpp/cmodule.h>
#include <osg/Camera>
#include <osg/Geometry>
#include <osg/ShapeDrawable>
#include <osgText/Text>

namespace inet::visualizer::maritime {

using namespace ::osg;

inline ShapeDrawable *shape(Group *parent, Shape *part, Vec4 color)
{
    auto drawable = new ShapeDrawable(part);
    drawable->setColor(color);
    parent->addChild(drawable);
    return drawable;
}

inline void box(Group *parent, Vec3 center, Vec3 size, Vec4 color)
{
    shape(parent, new ::osg::Box(center, size.x(), size.y(), size.z()), color);
}

inline std::string shortNodeName(const omnetpp::cModule *module)
{
    if (!module)
        return "?";
    if (const char *dn = module->getDisplayName(); dn && *dn)
        return dn;
    return module->getFullName();
}

inline std::string truncateLabel(const std::string& text, size_t maxLen)
{
    if (text.size() <= maxLen)
        return text;
    return text.substr(0, maxLen - 3) + "...";
}

inline osgText::Text *caption(Group *group, float x, float y, float size, Vec4 color, const char *value,
        const char *font = "DejaVuSans-Bold.ttf")
{
    auto label = new osgText::Text();
    label->setFont(font);
    label->setFontResolution(64, 64);
    label->setCharacterSize(size);
    label->setPosition(Vec3(x, y, 0));
    label->setColor(color);
    label->setText(value);
    group->addChild(label);
    return label;
}

// Draw a compact key in screen space, independent of trackball rotations.
inline Camera *createHudPanel(Group *world, float right, float bottom, float top, float opacity)
{
    auto camera = new Camera();
    camera->setReferenceFrame(Transform::ABSOLUTE_RF);
    camera->setProjectionMatrix(Matrix::ortho2D(0, 1600, 0, 800));
    camera->setViewMatrix(Matrix::identity());
    camera->setRenderOrder(Camera::POST_RENDER);
    camera->setClearMask(0);
    camera->setAllowEventFocus(false);
    auto state = camera->getOrCreateStateSet();
    state->setMode(GL_DEPTH_TEST, StateAttribute::OFF);
    state->setMode(GL_BLEND, StateAttribute::ON);
    auto panel = new Geometry();
    auto corners = new Vec3Array();
    for (float x : {28.f, right})
        for (float y : {bottom, top})
            corners->push_back(Vec3(x, y, 0));
    auto colors = new Vec4Array();
    colors->push_back(Vec4(.015, .068, .115, opacity));
    panel->setVertexArray(corners);
    panel->setColorArray(colors, Array::BIND_OVERALL);
    panel->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, 0, 4));
    camera->addChild(panel);
    world->addChild(camera);
    return camera;
}

} // namespace inet::visualizer::maritime

#endif
