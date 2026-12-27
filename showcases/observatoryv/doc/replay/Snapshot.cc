// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include <QApplication>
#include <QPalette>
#include <algorithm>
#include <fstream>
#include <sstream>

using namespace omnetpp;

class Snapshot : public cSimpleModule {
    cCanvas *canvas = nullptr;
    cFigure::Color ink, accent, paper, muted;

    void label(int x, int y, const std::string& text, int size, cFigure::Color color) {
        auto f = new cTextFigure();
        f->setText(text.c_str());
        f->setPosition({double(x),double(y)});
        f->setAnchor(cFigure::ANCHOR_W);
        f->setFont({"DejaVu Sans",size,cFigure::FONT_BOLD});
        f->setColor(color);
        canvas->addFigure(f);
    }
    void initialize() override {
        if (!qApp)
            throw cRuntimeError("Open the snapshot with Qtenv");
        canvas = getParentModule()->getCanvas();
        auto palette = qApp->palette();
        auto color = [&](QPalette::ColorRole role) {
            auto c = palette.color(role);
            return cFigure::Color(c.red(),c.green(),c.blue());
        };
        ink = color(QPalette::Text);
        accent = color(QPalette::Highlight);
        muted = color(QPalette::Mid);
        paper = color(QPalette::Base);
        int slot = par("slot");
        std::ifstream track("track.csv"), series("timeline.csv");
        std::string line;
        std::getline(track,line);
        std::getline(series,line);
        if (slot < 0 || slot >= 144)
            throw cRuntimeError("Choose a slot from 0 to 143");
        int fresh, receipts, alert, onset;
        for (int t = 0; t <= slot; ++t) {
            std::getline(series,line);
            std::replace(line.begin(),line.end(),',',' ');
            if (!(std::istringstream(line) >> fresh >> receipts >> alert >> onset))
                throw cRuntimeError("Missing timeline row");
        }
        label(27,30,"OBSERVATORY V     /     FLEET REPLAY",12,accent);
        label(27,63,"Slot " + std::to_string(slot) + "     ·     16 collectors     ·     1,024 instruments",16,ink);
        EV_INFO << "Replaying an archived observation window. The simulation clock remains at initialization." << endl;
        EV_INFO << "Slot " << slot << " covers deployment minutes " << slot*20 << " to " << (slot+1)*20 << "." << endl;
        EV_INFO << "The 16 sectors each contain an 8 by 8 sensor array." << endl;
        if (alert)
            EV_INFO << "Two nearby instruments corroborated an alert in sector " << alert << "." << endl;
        for (int i = 0; i < (slot+1)*16; ++i) {
            std::getline(track,line);
            if (i < slot*16)
                continue;
            std::replace(line.begin(),line.end(),',',' ');
            int t, id, available, urgent;
            double x,y,vx,vy,energy;
            if (!(std::istringstream(line) >> t >> id >> x >> y >> vx >> vy >> available >> energy >> urgent)
                || t != slot || id != i%16)
                throw cRuntimeError("Unexpected track identity");
            if (urgent)
                EV_INFO << "Response requested in sector " << id+1 << ". Collector " << id+1
                        << " starts at (" << x << ", " << y << ") m with velocity (" << vx << ", " << vy << ") m/s." << endl;
            double sx = 78 + 94*(id%8), sy = 223 - 94*(id/8);
            auto box = new cRectangleFigure();
            box->setBounds({sx-45,sy-45,90,90});
            box->setFilled(true);
            box->setFillColor(urgent ? accent : paper);
            box->setLineColor(id+1 == alert ? accent : muted);
            box->setLineWidth(id+1 == alert ? 4 : 1);
            canvas->addFigure(box);
            for (int k = 0; k < 64; ++k) {
                auto dot = new cOvalFigure();
                dot->setBounds({sx-36+10*(k%8),sy-36+10*(k/8),2,2});
                dot->setLineColor(urgent ? paper : muted);
                canvas->addFigure(dot);
            }
            double px = 78 + 94*x/300, py = 223 - 94*y/300;
            auto marker = new cOvalFigure();
            marker->setBounds({px-14,py-14,28,28});
            marker->setFilled(true);
            marker->setFillColor(available ? ink : muted);
            canvas->addFigure(marker);
            label(px-9,py,(id < 9 ? "0" : "")+std::to_string(id+1),10,paper);
        }
        label(30,294,"End of slot     /     "+std::to_string(fresh)+" fresh sites     /     "+std::to_string(receipts)+" reports received",12,ink);
        label(30,330,"Blue outline   •   new alert                         Blue fill   •   response requested",11,accent);
        label(30,362,"Markers show collector positions at the start of this 20-minute slot.",10,ink);
    }
};
Define_Module(Snapshot);
