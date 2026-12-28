// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include <QApplication>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QStyleFactory>
#include <QStyle>
#include <algorithm>
#include <QTimer>
#include <QVBoxLayout>
#include <fstream>
#include <sstream>
#include <vector>

struct Receipt { int arm, point, minute, site, selected, alarm; };
class StormView : public QWidget {
    std::vector<Receipt> rows;

  public:
    int frame = 0;
    StormView() {
        std::ifstream file("trace.csv");
        std::string line;
        std::getline(file,line);
        while (std::getline(file,line)) {
            std::replace(line.begin(),line.end(),',',' ');
            Receipt r{};
            if (!(std::istringstream(line)>>r.arm>>r.point>>r.minute>>r.site>>r.selected>>r.alarm) ||
                r.arm<0 || r.arm>=2 || r.point<0 || r.point>=3 || r.site/64!=28 ||
                r.minute<0 || r.minute>10)
                throw omnetpp::cRuntimeError("Invalid storm replay row");
            rows.push_back(r);
        }
        if (rows.empty()) throw omnetpp::cRuntimeError("Missing storm evidence");
        setFixedSize(1110,630);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPalette colors=qApp->palette();
        auto paper=colors.base().color(), ink=colors.text().color(), blue=colors.highlight().color();
        auto soft=colors.alternateBase().color(), muted=colors.dark().color().darker(150);
        p.fillRect(rect(),paper);
        auto label=[&](int x,int y,int size,QString s,QColor c,bool bold=false) {
            QFont f("DejaVu Sans");
            f.setPixelSize(size);
            f.setBold(bold);
            p.setFont(f);
            p.setPen(c);
            p.drawText(x,y,s);
        };
        int minute=frame/10;
        label(34,37,14,"OBSERVATORY VIII     /     Qtenv replay     /     Day 5     /     Sector 28",blue,true);
        label(34,84,31,"When can shore confirm the patch?",ink,true);
        label(874,80,31,QString("+%1 min").arg(frame/10.,0,'f',1),blue,true);
        label(34,117,17,"06:20 onset    ·    Regular shore service closed    ·    First 10 minutes of a 20-minute frame",muted);
        auto pos=[](int i) {return QPoint(58+38*(i%8),191+38*(i/8));};
        label(34,156,15,"ACOUSTIC RECEIVER",ink,true);
        for (int i=0;i<64;++i) {
            QPoint pt=pos(i);
            bool inside=i%8>=1 && i%8<=4 && i/8>=2 && i/8<=5;
            bool high=false, selected=false;
            for (auto r:rows) {
                if (r.arm==1 && r.point==0 && r.site%64==i && r.minute<=minute) {
                    high=true;
                    selected=r.selected && r.alarm<=minute;
                }
            }
            if (inside) p.fillRect(QRect(pt-QPoint(18,18),QSize(37,37)),blue.lighter(185));
            p.setPen(Qt::NoPen);
            p.setBrush(high?blue:colors.mid().color());
            p.drawEllipse(pt,high?9:5,high?9:5);
            if (selected) {
                p.setPen(QPen(ink,2));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(pt,14,14);
            }
        }
        label(34,505,14,"Tinted cells mark the simulated patch.",muted);
        label(34,528,14,"Rings mark the three local witnesses.",muted);
        const char *names[]={"Local","Gateway","Shore"};
        for (int arm=0;arm<2;++arm) {
            int y=150+198*arm;
            p.fillRect(QRect(385,y,693,180),soft);
            label(403,y+29,19,arm?"Receiver and emergency satellite":"Receiver only",ink,true);
            for (int k=0;k<3;++k) {
                int x=430+k*229, n=0, alarm=-1;
                for (auto r:rows)
                    if (r.arm==arm && r.point==k && r.minute<=minute) {++n; alarm=r.alarm;}
                bool ready=alarm>=0 && minute>=alarm;
                if (k>0) {
                    p.setPen(QPen(n?blue:colors.mid().color(),2,n?Qt::SolidLine:Qt::DashLine));
                    p.drawLine(x-207,y+74,x-23,y+74);
                }
                p.setBrush(ready?blue:paper);
                p.setPen(QPen(n?blue:colors.mid().color(),2));
                p.drawEllipse(QPoint(x,y+74),19,19);
                label(x-(n>=10?11:5),y+80,16,QString::number(n),
                      ready?colors.highlightedText().color():ink,true);
                label(x-19,y+121,17,names[k],ink,true);
                QString verdict=ready?QString("Alarm at +%1 min").arg(alarm):
                    (!arm && k==2?"Link closed":n?"Awaiting evidence":"Waiting");
                label(x-19,y+148,15,verdict,ready?blue:muted,ready);
            }
        }
        QString explanation = minute<2?"A temperature rise triggers a faster sample. The collector has no reports yet.":
            minute<3?"The full sample is ready. The usual collector contact is unavailable.":
            minute<4?"The reserve receiver supplies three adjacent witnesses for a local alarm.":
            minute<5?"Both gateways can confirm the event. The regular shore path is still closed.":
            minute<6?"Four reports arrive via satellite. Their receipt order has yet to form the required group.":
            "At +6 minutes, shore confirms the event via satellite. The receiver alone cannot reach shore.";
        label(34,574,17,explanation,ink,true);
        label(34,605,14,"Counts show recorded high readings. Receipts occur at whole minutes. Lines illustrate the service path.",muted);
    }
};

class Replay : public omnetpp::cSimpleModule {
    QWidget *window=nullptr;
    void initialize() override {
        if (!qApp) throw omnetpp::cRuntimeError("Use Qtenv for this replay");
        qApp->setStyle(QStyleFactory::create("Fusion"));
        qApp->setPalette(qApp->style()->standardPalette());
        window=new QWidget;
        window->setWindowTitle("Observatory VIII | storm replay");
        auto layout=new QVBoxLayout(window);
        auto view=new StormView;
        layout->addWidget(view);
        auto buttons=new QHBoxLayout;
        auto play=new QPushButton("Play");
        auto slider=new QSlider(Qt::Horizontal);
        slider->setRange(0,100);
        buttons->addWidget(play);
        buttons->addWidget(new QLabel("Minutes after onset"));
        buttons->addWidget(slider);
        layout->addLayout(buttons);
        auto timer=new QTimer(window);
        timer->setInterval(200);
        QObject::connect(slider,&QSlider::valueChanged,window,[=](int n){view->frame=n;view->update();});
        QObject::connect(timer,&QTimer::timeout,window,[=](){slider->setValue((slider->value()+1)%101);});
        QObject::connect(play,&QPushButton::clicked,window,[=](){
            if (timer->isActive()) {timer->stop();play->setText("Play");}
            else {timer->start();play->setText("Pause");}
        });
        window->show();
        auto capture=qgetenv("REPLAY_CAPTURE_DIR");
        if (!capture.isEmpty()) QTimer::singleShot(500,window,[=](){
            QDir out(QString::fromLocal8Bit(capture));
            out.mkpath(".");
            for (int i=0;i<=100;++i) {
                slider->setValue(i);
                qApp->processEvents();
                if (!window->grab().save(out.filePath(QString("frame-%1.png").arg(i,3,10,QChar('0')))))
                    qFatal("Unable to capture storm view");
            }
            qApp->quit();
        });
    }
    ~Replay() override { delete window; }
};
Define_Module(Replay);
