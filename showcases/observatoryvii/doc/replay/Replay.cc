// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineF>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <fstream>
#include <sstream>
#include <vector>

struct Row { int tick, site, vehicle; double energy, voltage; int bearer, received, shore; double x,y,depth; int state; double temperature,residual,harvest; };
class ReplayDisplay : public QWidget {
public:
    std::vector<Row> rows; int tick=7200, site=0, onset=-1, eventSector=-1;
    ReplayDisplay() {
        std::ifstream in("trace.csv"); std::string line; std::getline(in,line);
        while(std::getline(in,line)) { for(char& c:line) if(c==',') c=' '; Row r{};
            if (!(std::istringstream(line)>>r.tick>>r.site>>r.vehicle>>r.energy>>r.voltage>>r.bearer>>r.received>>r.shore>>r.x>>r.y>>r.depth>>r.state>>r.temperature>>r.residual>>r.harvest)) throw omnetpp::cRuntimeError("Invalid trace row"); rows.push_back(r); }
        if(rows.empty()) throw omnetpp::cRuntimeError("Empty trace");
        std::ifstream events("events.csv"); int day, eventOnset, sector; char comma;
        while(events >> day >> comma >> eventOnset >> comma >> sector) if(day==100){onset=eventOnset;eventSector=sector;break;}
        if(onset<0) throw omnetpp::cRuntimeError("Missing day 100 event");
        site=rows.front().site; setMinimumSize(1080,620);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.fillRect(rect(), qApp->palette().base());
        const auto pal=qApp->palette(); QColor ink=pal.text().color(), muted=pal.color(QPalette::Dark).darker(140), blue=pal.highlight().color();
        auto hue=[&](int offset){ QColor c=blue.toHsv(); c.setHsv((c.hue()+offset+360)%360,c.saturation(),c.value()); return c; };
        QColor accent=hue(160);
        auto text=[&](int x,int y,int size,QString s,QColor c,bool bold=false){QFont f("DejaVu Sans",size); f.setBold(bold); p.setFont(f); p.setPen(c); p.drawText(x,y,s);};
        const Row *r=nullptr; for(const auto& a:rows) if(a.tick==tick && a.site==site) {r=&a;break;}
        text(32,40,11,"OBSERVATORY VII  /  ARCHIVED CAMPAIGN REPLAY",blue,true);
        if(!r) {text(32,90,16,"No recorded row for this selection",ink);return;}
        text(32,78,20,QString("Day 100   ·   slot %1   ·   site %2").arg(tick).arg(site),ink,true);
        text(32,117,11,"SENSOR AND OBSERVATION",blue,true);
        text(32,153,15,QString("Battery  %1 J   /   %2 V").arg(r->energy,0,'f',2).arg(r->voltage,0,'f',2),ink,true);
        QString temperature = r->temperature == 0 ? "unavailable" : QString("%1 °C").arg(r->temperature,0,'f',2);
        static const char *states[]={"Dormant","Normal","Suspicious","Confirming","Active","Recovery"};
        QString state = r->state>=0 && r->state<6 ? states[r->state] : "Unknown";
        text(32,186,12,QString("Temperature  %1   ·   residual  %2 °C").arg(temperature).arg(r->residual,0,'f',2),ink);
        text(32,218,12,QString("Harvest this slot  %1 J   ·   state %2").arg(r->harvest,0,'f',4).arg(state),ink);
        static const char *names[]={"Sleeping","Acoustic","Optical","Magnetic","Offline"};
        QColor colors[]={muted,blue,hue(-65),hue(65),accent};
        int b=(r->bearer>=0&&r->bearer<5)?r->bearer:0;
        text(32,275,11,"RECORDED HANDOFF",blue,true);
        text(32,310,17,QString("Bearer  %1").arg(names[b]),colors[b],true);
        text(32,345,13,QString("Vehicle receipt   %1").arg(r->received?"YES":"—"),r->received?blue:muted,true);
        text(32,378,13,QString("Shore receipt       %1").arg(r->shore?"YES":"—"),r->shore?blue:muted,true);
        text(32,430,11,"VEHICLE POSITION",blue,true);
        text(32,465,12,QString("(%1, %2) m   ·   depth %3 m").arg(r->x,0,'f',0).arg(r->y,0,'f',0).arg(r->depth,0,'f',0),ink);
        text(32,513,10,"Receipts can refer to an earlier queued observation.",muted);
        text(32,539,10,"A slot represents 20 minutes; this is a replay, not a new run.",muted);
        text(600,117,11,QString("SECTOR %1  /  PROJECTED GEOMETRY").arg(r->vehicle),blue,true);
        // Isometric projection of the modeled horizontal grid; site depth is 50 m.
        auto project=[](double x,double y,double z){ return QPointF(810+(x-y)*0.86, 195+(x+y)*0.38+z*2.0); };
        double originX=300*(r->vehicle%8)-112, originY=300*(r->vehicle/8)-112;
        p.setPen(QPen(pal.color(QPalette::Midlight),1));
        for(int i=0;i<8;i++){p.drawLine(project(32*i,0,50),project(32*i,224,50));p.drawLine(project(0,32*i,50),project(224,32*i,50));}
        int phase=tick-onset;
        for(int i=0;i<64;i++){QPointF pt=project(32*(i%8),32*(i/8),50);
            bool affected=r->vehicle==eventSector && phase>=0 && phase<3 && i%8>=1+phase && i%8<5+phase && i/8>=2 && i/8<6;
            if(affected){p.setPen(QPen(hue(65),2));p.setBrush(Qt::NoBrush);p.drawRect(QRectF(pt.x()-9,pt.y()-9,18,18));}
            p.setPen(Qt::NoPen);p.setBrush(i==site%64?accent:muted);p.drawEllipse(pt,i==site%64?7:4,i==site%64?7:4);}
        QPointF node=project(32*(site%8),32*(site/8%8),50), vehicle=project(r->x-originX,r->y-originY,r->depth);
        if(r->bearer>=1 && r->bearer<=3){p.setPen(QPen(colors[b],3,Qt::DashLine));p.drawLine(node,vehicle);}
        // Separate overlapping symbols with a leader; the true projected position remains at its end.
        QPointF marker=vehicle;
        if(QLineF(node,vehicle).length()<20) { marker += QPointF(0,-24); p.setPen(QPen(ink,1)); p.drawLine(vehicle,marker); }
        p.setPen(QPen(ink,2));p.setBrush(hue(-65));p.drawEllipse(marker,10,7);
        text(610,530,10,"Ellipse: vehicle   ·   large dot: selected site   ·   small dots: sites",ink);
        text(610,555,10,"Squares: event patch   ·   dashed line: bearer, not a packet path",muted);
    }
};
class Replay : public omnetpp::cSimpleModule {
    QWidget *window=nullptr;
    void initialize() override {
        if(!qApp) throw omnetpp::cRuntimeError("Replay needs Qtenv");
        window=new QWidget; window->setWindowTitle("Observatory VII | campaign replay");
        auto layout=new QVBoxLayout(window); auto controls=new QHBoxLayout; auto d=new ReplayDisplay;
        auto site=new QComboBox; for(int i=0;i<64;i++) site->addItem(QString("Site %1").arg(d->rows.front().vehicle*64+i));
        auto slider=new QSlider(Qt::Horizontal); slider->setRange(7200,7271); auto play=new QPushButton("Play");
        controls->addWidget(site); controls->addWidget(play); controls->addWidget(new QLabel("Slot")); controls->addWidget(slider,1); layout->addLayout(controls); layout->addWidget(d);
        QObject::connect(slider,&QSlider::valueChanged,window,[=](int n){d->tick=n;d->update();});
        QObject::connect(site,qOverload<int>(&QComboBox::currentIndexChanged),window,[=](int n){d->site=d->rows.front().vehicle*64+n;d->update();});
        auto timer=new QTimer(window);timer->setInterval(500);QObject::connect(timer,&QTimer::timeout,window,[=](){slider->setValue(slider->value()==7271?7200:slider->value()+1);});
        QObject::connect(play,&QPushButton::clicked,window,[=](){if(timer->isActive()){timer->stop();play->setText("Play");}else{timer->start();play->setText("Pause");}});
        window->show();
        // Batch captures are made from this actual Qtenv widget, with recorded rows.
        QByteArray capture=qgetenv("REPLAY_CAPTURE_DIR"); if(!capture.isEmpty()) QTimer::singleShot(500,window,[=](){
            QDir out(QString::fromLocal8Bit(capture)); out.mkpath("."); int frame=0;
            for(int t=7200;t<=7271;t++) { int chosen=-1; for(const auto& a:d->rows) if(a.tick==t && a.received && a.bearer>=1 && a.bearer<=3){chosen=a.site;break;}
                if(chosen<0) for(const auto& a:d->rows) if(a.tick==t && a.bearer>=1 && a.bearer<=3){chosen=a.site;break;}
                if(chosen<0) chosen=d->rows.front().site;
                site->setCurrentIndex(chosen%64);slider->setValue(t);qApp->processEvents(); window->grab().save(out.filePath(QString("frame-%1.png").arg(frame++,3,10,QChar('0')))); }
            qApp->quit(); });
    }
    ~Replay() override { delete window; }
};
Define_Module(Replay);
