#pragma once
#include <QString>
#include <QByteArray>
class QWidget;
struct CommandShortcutData {
    QString name,command,icon="utilities-terminal",directory;
    bool terminal=true,keepOpen=true;
};
namespace CommandShortcut {
bool managed(const QByteArray &contents);
bool validate(const CommandShortcutData &data,QString *error);
bool decode(const QByteArray &contents,CommandShortcutData *data,QString *error);
QByteArray encode(const CommandShortcutData &data,const QByteArray &original={});
QString create(const QString &directory,const CommandShortcutData &data,QString *error);
bool launch(const CommandShortcutData &data,QString *error);
QString chooseApplicationIcon(QWidget *parent);
}
