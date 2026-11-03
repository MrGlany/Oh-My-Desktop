#pragma once
#include <QFont>
#include <QFontMetrics>
#include <QStringList>
#include <QTextLayout>
#include <QTextOption>

// Cache explicit line breaks so measurement, highlight and painting all agree.
inline QString desktopLabelText(const QFont &font,const QString &name,int width,int maxLines){
    if(name.isEmpty()||width<=0||maxLines<=0)return {};
    QTextLayout layout(name,font);
    QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);layout.setTextOption(option);
    const QFontMetrics metrics(font);QStringList lines;
    layout.beginLayout();
    while(lines.size()<maxLines){
        QTextLine line=layout.createLine();if(!line.isValid())break;
        line.setLineWidth(width);
        QString text=name.mid(line.textStart(),line.textLength()).trimmed();
        const int end=line.textStart()+line.textLength();
        if(lines.size()+1==maxLines&&!name.mid(end).trimmed().isEmpty())text+=QChar(0x2026);
        lines.append(metrics.elidedText(text,Qt::ElideRight,width));
    }
    layout.endLayout();
    return lines.join('\n');
}
