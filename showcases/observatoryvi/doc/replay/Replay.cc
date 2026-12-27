// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct Row { int tick, site, vehicle; double energy, voltage; int bearer, received, shore; double x,y,depth; };
class ReplayDisplay : public QWidget {
public:
    std::vector<Row> rows;
    int tick=7200, sector=0, sensor=0;
    ReplayDisplay() {
        std::ifstream in("track.csv"); std::string line; std::getline(in,line);
        while (std::getline(in,line)) {
            for (char& c : line) if (c==',') c=' ';
            Row r{};
            if (!(std::istringstream(line) >> r.tick >> r.site >> r.vehicle >> r.energy >> r.voltage >> r.bearer >> r.received >> r.shore >> r.x >> r.y >> r.depth))
                throw omnetpp::cRuntimeError("Invalid replay trace row");
            rows.push_back(r);
        }
        if (rows.empty()) throw omnetpp::cRuntimeError("Empty replay trace");
        setMinimumSize(900,510);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const auto pal=qApp->palette(); p.fillRect(rect(),pal.base());
        auto text=[&](int x,int y,int size,QString s,QColor c,bool bold=false) { QFont f("DejaVu Sans",size); f.setBold(bold); p.setFont(f); p.setPen(c); p.drawText(x,y,s); };
        QColor ink=pal.text().color(), accent=pal.highlight().color(), muted=pal.color(QPalette::Mid);
        text(32,42,12,"OBSERVATORY VI   /   CAMPAIGN REPLAY",accent,true);
        text(32,82,20,QString("Slot %1  ·  vehicle %2  ·  site %3").arg(tick).arg(sector).arg(sector*64+sensor),ink,true);
        const Row *r=nullptr; for (const auto& a:rows) if (a.tick==tick && a.site==sector*64+sensor) {r=&a; break;}
        if (!r) { text(32,130,13,"No recorded observation for this selection",ink); return; }
        static const char *names[]={"Sleeping","Acoustic","Optical","Magnetic","Offline"};
        text(32,132,11,"SITE BATTERY  /  VEHICLE POSITION",accent,true);
        text(32,174,16,QString("Energy  %1 J    ·    Voltage  %2 V").arg(r->energy,0,'f',2).arg(r->voltage,0,'f',2),ink,true);
        text(32,210,13,QString("Position  (%1, %2) m    ·    Depth  %3 m").arg(r->x,0,'f',1).arg(r->y,0,'f',1).arg(r->depth,0,'f',1),ink);
        text(32,270,11,"OBSERVATION HANDOFF",accent,true);
        text(32,312,17,QString("Bearer   %1").arg(r->bearer>=0&&r->bearer<5?names[r->bearer]:"Unknown"),ink,true);
        text(32,350,13,QString("Vehicle received   %1").arg(r->received?"YES":"—"),r->received?accent:muted,true);
        text(32,387,13,QString("Shore received       %1").arg(r->shore?"YES":"—"),r->shore?accent:muted,true);
        text(590,132,11,"FLEET  /  SELECTED VEHICLE",accent,true);
        for (int i=0;i<32;++i) {
            int x=590+(i%8)*34, y=155+(i/8)*38;
            p.setPen(i==sector?accent:muted); p.setBrush(i==sector?accent:pal.base().color());
            p.drawEllipse(x,y,25,25);
            QFont f("DejaVu Sans",8); f.setBold(i==sector); p.setFont(f);
            p.setPen(i==sector?pal.highlightedText().color():ink);
            p.drawText(QRect(x,y,25,25),Qt::AlignCenter,QString::number(i));
        }
        text(590,353,10,"32 vehicles  ·  8 sites per vehicle shown",muted);
        p.setPen(muted); p.drawLine(32,420,width()-32,420);
        text(32,453,10,"Each slot spans 20 minutes. Receipts may refer to an earlier queued sample.",ink);
        text(32,478,10,"Archived campaign decisions and positions · no simulation is rerun",muted);
    }
};
class Replay : public omnetpp::cSimpleModule {
    QWidget *window=nullptr;
    void initialize() override {
        if (!qApp) throw omnetpp::cRuntimeError("Replay needs Qtenv");
        window=new QWidget; window->setWindowTitle("Observatory VI | campaign replay");
        auto layout=new QVBoxLayout(window); auto controls=new QHBoxLayout;
        auto display=new ReplayDisplay; auto sector=new QComboBox; auto site=new QComboBox; auto slider=new QSlider(Qt::Horizontal); auto play=new QPushButton("Play");
        for(int i=0;i<32;++i) sector->addItem(QString("Vehicle %1").arg(i));
        for(int i=0;i<8;++i) site->addItem(QString("Site offset %1").arg(i));
        slider->setRange(7200,7271); slider->setValue(7200);
        controls->addWidget(sector); controls->addWidget(site); controls->addWidget(play); controls->addWidget(new QLabel("Slot")); controls->addWidget(slider,1);
        layout->addLayout(controls); layout->addWidget(display);
        QObject::connect(slider,&QSlider::valueChanged,window,[=](int n){display->tick=n;display->update();});
        QObject::connect(sector,qOverload<int>(&QComboBox::currentIndexChanged),window,[=](int n){display->sector=n;display->update();});
        QObject::connect(site,qOverload<int>(&QComboBox::currentIndexChanged),window,[=](int n){display->sensor=n;display->update();});
        auto timer=new QTimer(window); timer->setInterval(500);
        QObject::connect(timer,&QTimer::timeout,window,[=](){slider->setValue(slider->value()==slider->maximum()?slider->minimum():slider->value()+1);});
        QObject::connect(play,&QPushButton::clicked,window,[=](){if(timer->isActive()){timer->stop();play->setText("Play");}else{timer->start();play->setText("Pause");}});
        window->show();
    }
    ~Replay() override { delete window; }
};
Define_Module(Replay);
