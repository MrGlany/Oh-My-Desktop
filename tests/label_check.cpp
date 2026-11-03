#include "desktoplabel.h"
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <cstdio>
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    QFont font("DejaVu Sans Mono");font.setPixelSize(12);QFontMetrics fm(font);
    const int width=qMax(fm.horizontalAdvance("Android"),fm.horizontalAdvance("(эмуль)"))+3;
    auto check=[&](const QString &name,const QString &expected){const QString value=desktopLabelText(font,name,width,2);if(value!=expected){fprintf(stderr,"%s -> %s (expected %s)\n",qPrintable(name),qPrintable(value),qPrintable(expected));return false;}return true;};
    if(!check("Android Studio","Android\nStudio")||!check("Pixel 8 (эмуль)","Pixel 8\n(эмуль)"))return 1;
    const QString longName=desktopLabelText(font,"VeryLongUnbrokenApplicationName",width,2);
    if(longName.split('\n').size()!=2||!longName.endsWith(QChar(0x2026)))return 2;
    for(const auto &line:longName.split('\n'))if(fm.horizontalAdvance(line)>width)return 3;
    const QString selected=desktopLabelText(font,"Android Studio Tools",width,3);
    if(selected!="Android\nStudio\nTools")return 4;
    if(!desktopLabelText(font,"anything",0,2).isEmpty()||!desktopLabelText(font,"anything",width,0).isEmpty())return 5;
    if(argc>1){
        QImage image(380,180,QImage::Format_ARGB32);image.fill(QColor("#22222e"));QPainter painter(&image);painter.setFont(font);painter.setPen(Qt::white);
        for(int n=0;n<2;++n){const QString title=n?"Pixel 8 (эмуль)":"Android Studio";const int x=50+n*180;painter.setBrush(QColor("#bcb2ef"));painter.setPen(Qt::NoPen);painter.drawRoundedRect(QRect(x+8,22,36,36),9,9);painter.setPen(Qt::white);painter.drawText(QRect(x,70,width,80),Qt::AlignTop|Qt::AlignHCenter,desktopLabelText(font,title,width,2));}
        painter.end();if(!image.save(QString::fromLocal8Bit(argv[1])))return 6;
    }
    puts("PASS word-boundary wrapping, Cyrillic brackets, long-word fallback, elision and selected labels");return 0;
}
