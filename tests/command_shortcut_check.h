#pragma once
#include "commandshortcut.h"
#include "commandshortcutdialog.h"
#include "filepropertiesdialog.h"
#include "desktopapplaunch.h"
#include <QPlainTextEdit>
#include <QListWidget>
#include <QFileDialog>
#include <QJsonArray>

static int commandShortcutCheck(){
    const QString root=qEnvironmentVariable("OMD_DESKTOP_DIR");if(!root.contains("command-shortcut-check"))return 11;
    QDir().mkpath(root);
    auto write=[](const QString &path,const QByteArray &bytes){QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::NewOnly)&&f.write(bytes)==bytes.size();};
    auto read=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const QString sentinel=root+"/MUST-NOT-RUN";
    CommandShortcutData d;d.name="Моя команда";d.directory=root;d.command="printf '%s\\n' \"$HOME %U 100% \\\"цитата\\\"\" && touch '"+sentinel+"'\nprintf done";
    const QByteArray encoded=CommandShortcut::encode(d);
    CommandShortcutData decoded;QString error;
    if(encoded.isEmpty()||!CommandShortcut::decode(encoded,&decoded,&error)||decoded.command!=d.command||decoded.directory!=root)return 12;
    const QByteArray original=encoded+"\n[Desktop Action Extra]\nName=Keep me\nExec=true\n";
    decoded.icon="folder";const auto updated=CommandShortcut::encode(decoded,original);
    if(!updated.contains("[Desktop Action Extra]\nName=Keep me\nExec=true")||!CommandShortcut::decode(updated,&decoded,&error)||decoded.command!=d.command)return 13;
    const QString first=CommandShortcut::create(root,d,&error);if(first.isEmpty()||QFileInfo::exists(sentinel))return 14;
    QProcess validator;validator.start("/usr/bin/desktop-file-validate",{first});if(!validator.waitForFinished()||validator.exitCode()!=0){fprintf(stderr,"desktop validation: %s\n",validator.readAllStandardOutput().constData());return 15;}
    if(!QFile::link(root+"/missing-target",root+"/Моя команда (2).desktop"))return 16;
    const QString duplicate=CommandShortcut::create(root,d,&error);
    if(!duplicate.endsWith(" (3).desktop")||read(first)!=encoded||!QFileInfo(root+"/Моя команда (2).desktop").isSymLink())return 17;
    if(QFile::permissions(first)&(QFile::ReadGroup|QFile::ReadOther|QFile::WriteGroup|QFile::WriteOther))return 18;
    auto bad=d;bad.name="bad\nExec=touch injected";if(!CommandShortcut::create(root,bad,&error).isEmpty())return 19;
    auto corrupt=encoded;corrupt.replace(d.command.toUtf8().toBase64(),"%%%%");if(CommandShortcut::decode(corrupt,&decoded,&error))return 20;
    QImage icon(64,64,QImage::Format_ARGB32);icon.fill(Qt::blue);const QString image=root+"/selected.png";if(!icon.save(image))return 21;
    const QString appDir=qEnvironmentVariable("XDG_DATA_HOME")+"/applications";QDir().mkpath(appDir);
    const QString app=appDir+"/org.fixture.Icon.desktop";
    if(!write(app,("[Desktop Entry]\nType=Application\nName=Fixture Icon App\nIcon="+image+"\nExec=touch '"+sentinel+"'\n").toUtf8()))return 22;
    auto selectApp=[&]{
        QTimer::singleShot(40,[&]{
            auto *picker=qobject_cast<PropertiesDialog*>(QApplication::activeModalWidget());
            if(picker)emit picker->applicationShortcutRequested(app);
        });
    };
    {
        CommandShortcutDialog dialog(root);dialog.show();
        dialog.findChild<QLineEdit*>("CommandName")->setText("Cancelled");
        dialog.findChild<QPlainTextEdit*>("CommandText")->setPlainText(d.command);
        selectApp();dialog.findChild<QPushButton*>("CommandIconApplication")->click();
        if(dialog.findChild<QLineEdit*>("CommandIconValue")->text()!=image||QFileInfo::exists(sentinel))return 23;
        if(qEnvironmentVariableIsSet("OMD_COMMAND_PREVIEW"))dialog.grab().save(qEnvironmentVariable("OMD_COMMAND_PREVIEW"));
        dialog.reject();if(QFileInfo::exists(root+"/Cancelled.desktop"))return 24;
    }
    auto *leftScreen=new LayoutTestScreen("HDMI-A-1",0);auto *rightScreen=new LayoutTestScreen("DP-1",1920);
    QWindowSystemInterface::handleScreenAdded(leftScreen);QWindowSystemInterface::handleScreenAdded(rightScreen);
    const int result=[&]()->int{
        DesktopScene left(leftScreen->screen()),right(rightScreen->screen());left.resize(1920,1080);right.resize(1920,1080);left.show();right.show();QTest::qWait(500);
        auto *model=DesktopLayout::instance();auto sets=model->pageSets();sets["DP-1"].append(DesktopPage{"work","Работа"});sets["DP-1"].append(DesktopPage{"other","Другая"});
        if(!model->replacePages(sets)||!right.setCurrentPage("work"))return 25;QTest::qWait(350);
        const QPoint click(380,260);
        QContextMenuEvent context(QContextMenuEvent::Keyboard,click,right.mapToGlobal(click));QCoreApplication::sendEvent(&right,&context);
        QMetaObject::invokeMethod(&right,"closeAllMenus",Qt::DirectConnection);
        bool accepted=false;
        QTimer::singleShot(30,[&]{
            auto *dialog=dynamic_cast<CommandShortcutDialog*>(QApplication::activeModalWidget());if(!dialog)return;
            dialog->findChild<QLineEdit*>("CommandName")->setText("Context command");dialog->findChild<QPlainTextEdit*>("CommandText")->setPlainText(d.command);dialog->findChild<QLineEdit*>("CommandIconValue")->setText(image);
            right.setCurrentPage("other");
            dialog->findChild<QPushButton*>("CommandCreate")->click();accepted=true;
        });
        QMetaObject::invokeMethod(&right,"onCommandShortcut",Qt::DirectConnection);QTest::qWait(500);
        const QString created=root+"/Context command.desktop";
        if(!accepted||!QFileInfo::exists(created)||model->owner("Context command.desktop")!="DP-1"||model->entryPage("Context command.desktop")!="work"||QFileInfo::exists(sentinel))return 26;
        if(layoutIcon(left,"Context command.desktop")||layoutIcon(right,"Context command.desktop"))return 27;
        if(!right.setCurrentPage("work"))return 28;QTest::qWait(400);
        auto *item=layoutIcon(right,"Context command.desktop");if(!item||(item->pos()-click).manhattanLength()>170)return 29;
        const QByteArray before=read(created);
        {FilePropertiesDialog cancelled{QFileInfo(created)};cancelled.findChild<QPlainTextEdit*>("LauncherShellCommand")->setPlainText("touch should-not-run");cancelled.reject();}
        if(read(created)!=before)return 30;
        {
            FilePropertiesDialog properties{QFileInfo(created)};properties.show();
            auto *command=properties.findChild<QPlainTextEdit*>("LauncherShellCommand");if(!command||command->toPlainText()!=d.command)return 31;
            command->setPlainText(d.command+"\nprintf 'literal %f %U'");
            properties.findChild<QLineEdit*>("LauncherName")->setText("Edited command");
            properties.findChild<QCheckBox*>("LauncherTerminal")->setChecked(false);
            selectApp();properties.findChild<QPushButton*>("ChooseApplicationIcon")->click();
            auto *buttons=properties.findChild<QDialogButtonBox*>();buttons->button(QDialogButtonBox::Apply)->click();
            if(!CommandShortcut::decode(read(created),&decoded,&error)||decoded.command!=d.command+"\nprintf 'literal %f %U'"||decoded.terminal||decoded.icon!=image||QFileInfo::exists(sentinel))return 32;
            properties.reject();
        }
        QTest::qWait(100);
        if(!item->tipText().contains("Edited command"))return 33;
        // A theme/file icon selection never executes the selected application's Exec.
        if(read(app).isEmpty()||QFileInfo::exists(sentinel))return 34;
        const QString bin=root+"/fake-bin",output=root+"/launch.json";QDir().mkpath(bin);
        if(!write(bin+"/kitty","#!/bin/sh\nexit 99\n")||!write(bin+"/systemd-run","#!/usr/bin/python3\nimport json,os,sys\nwith open(os.environ['OMD_COMMAND_CAPTURE'],'w') as f: json.dump({'argv':sys.argv[1:],'cwd':os.getcwd()},f)\n"))return 35;
        QFile::setPermissions(bin+"/kitty",QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);QFile::setPermissions(bin+"/systemd-run",QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        const auto oldPath=qgetenv("PATH"),oldBus=qgetenv("DBUS_SESSION_BUS_ADDRESS"),oldTerm=qgetenv("TERMINAL");
        qputenv("PATH",QFile::encodeName(bin));qputenv("DBUS_SESSION_BUS_ADDRESS","fixture-only");qputenv("TERMINAL","kitty");qputenv("OMD_COMMAND_CAPTURE",QFile::encodeName(output));
        auto capture=[&]{for(int n=0;n<200&&!QFileInfo::exists(output);++n)QTest::qWait(15);return QJsonDocument::fromJson(read(output)).object();};
        QMetaObject::invokeMethod(&right,"onOpenRequested",Qt::DirectConnection,Q_ARG(QFileInfo,QFileInfo(created)));
        auto json=capture();auto argv=json.value("argv").toArray();
        if(argv.isEmpty()||argv.last().toString()!=decoded.command||json.value("cwd").toString()!=root||QFileInfo::exists(sentinel))return 36;
        QFile::remove(output);decoded.terminal=true;decoded.keepOpen=true;
        if(!CommandShortcut::launch(decoded,&error))return 37;
        json=capture();argv=json.value("argv").toArray();
        bool kitty=false,hold=false;for(const auto &value:argv){kitty|=value.toString()==bin+"/kitty";hold|=value.toString().contains("read -r omd_reply");}
        if(!kitty||!hold||argv.last().toString()!=decoded.command||QFileInfo::exists(sentinel))return 38;
        qputenv("PATH",oldPath);qputenv("DBUS_SESSION_BUS_ADDRESS",oldBus);qputenv("TERMINAL",oldTerm);
        return 0;
    }();
    QWindowSystemInterface::handleScreenRemoved(leftScreen);QWindowSystemInterface::handleScreenRemoved(rightScreen);
    if(result)fprintf(stderr,"FAIL command shortcut test: %d\n",result);
    else puts("PASS command shortcuts: metadata quoting, no execution on creation/edit, no overwrite, properties/icons, original page/position and independent shell/Kitty launches");
    return result;
}
