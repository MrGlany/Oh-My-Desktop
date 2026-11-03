#include "commandshortcut.h"
#include "launcherutil.h"
#include "propertiesdialog.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QIcon>

namespace {
QString unescape(const QString &s){QString out;for(int i=0;i<s.size();++i){if(s[i]=='\\'&&i+1<s.size()){const QChar c=s[++i];out+=c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':c=='s'?' ':c;}else out+=s[i];}return out;}
QString escape(QString s){s.replace('\\',"\\\\");s.replace('\n',"\\n");s.replace('\r',"\\r");s.replace('\t',"\\t");if(s.startsWith(' '))s.replace(0,1,"\\s");if(s.endsWith(' '))s.chop(1),s+="\\s";return s;}
QMap<QString,QString> fields(const QByteArray &contents){QMap<QString,QString> result;bool main=false;for(const auto &raw:QString::fromUtf8(contents).split('\n')){const QString line=raw.trimmed();if(line.startsWith('[')){main=line=="[Desktop Entry]";continue;}if(!main||line.startsWith('#'))continue;int n=line.indexOf('=');if(n>0)result.insert(line.left(n).trimmed(),unescape(line.mid(n+1)));}return result;}
QString argument(QString s){s.replace('\\',"\\\\");s.replace('"',"\\\"");s.replace('$',"\\$");s.replace('`',"\\`");s.replace('%',"%%");return escape('"'+s+'"');}
QString holdScript(){return QStringLiteral("eval \"$1\"; omd_status=$?; printf '\\nPress Enter to close...'; read -r omd_reply; exit \"$omd_status\"");}
QStringList shellArguments(const CommandShortcutData &d){return d.terminal&&d.keepOpen?QStringList{"-c",holdScript(),"oh-my-desktop",d.command}:QStringList{"-c",d.command};}
}
bool CommandShortcut::managed(const QByteArray &contents){return fields(contents).value("X-OhMyDesktop-Command")=="true";}
bool CommandShortcut::validate(const CommandShortcutData &d,QString *error){
    auto fail=[&](const QString &s){if(error)*error=s;return false;};
    if(d.name.trimmed().isEmpty()||d.name.contains('\n')||d.name.contains('\r')||d.name.contains(QChar::Null))return fail("Введите название в одну строку.");
    if(d.command.trimmed().isEmpty()||d.command.contains(QChar::Null)||d.command.toUtf8().size()>32768)return fail("Введите команду (до 32 КиБ, без нулевых символов).");
    if(d.icon.contains(QChar::Null)||d.directory.contains(QChar::Null))return fail("Недопустимый символ в значке или рабочей папке.");
    if(!d.directory.isEmpty()&&!QDir::isAbsolutePath(d.directory))return fail("Рабочая папка должна быть указана полным путём.");
    return true;
}
bool CommandShortcut::decode(const QByteArray &contents,CommandShortcutData *d,QString *error){
    const auto f=fields(contents);
    if(f.value("X-OhMyDesktop-Command")!="true"){if(error)*error="Это не ярлык команды.";return false;}
    const auto decoded=QByteArray::fromBase64Encoding(f.value("X-OhMyDesktop-CommandBase64").toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
    if(!decoded){if(error)*error="Повреждена команда в ярлыке.";return false;}
    d->name=f.value("Name");d->command=QString::fromUtf8(decoded.decoded);d->icon=f.value("Icon");d->directory=f.value("Path");
    d->terminal=f.value("Terminal")=="true";d->keepOpen=f.value("X-OhMyDesktop-KeepTerminal","true")=="true";
    if(d->command.toUtf8()!=decoded.decoded){if(error)*error="Некорректная кодировка команды.";return false;}
    return validate(*d,error);
}
QByteArray CommandShortcut::encode(const CommandShortcutData &d,const QByteArray &original){
    QString error;if(!validate(d,&error))return {};
    QString exec="/bin/sh";for(const auto &arg:shellArguments(d))exec+=' '+argument(arg);
    QMap<QString,QString> values{{"Type","Application"},{"Name",escape(d.name.trimmed())},{"Exec",exec},{"Icon",escape(d.icon)},
        {"Path",escape(d.directory)},{"Terminal",d.terminal?"true":"false"},{"X-OhMyDesktop-Command","true"},
        {"X-OhMyDesktop-CommandBase64",QString::fromLatin1(d.command.toUtf8().toBase64())},{"X-OhMyDesktop-KeepTerminal",d.keepOpen?"true":"false"}};
    QStringList lines;bool main=false,seen=false;
    auto appendMissing=[&]{for(auto it=values.cbegin();it!=values.cend();++it)lines<<it.key()+'='+it.value();values.clear();};
    for(const auto &line:QString::fromUtf8(original).split('\n')){
        const auto trimmed=line.trimmed();
        if(trimmed.startsWith('[')){
            if(main)appendMissing();
            main=trimmed=="[Desktop Entry]";seen|=main;
        }
        const int n=trimmed.indexOf('=');
        if(main&&n>0&&values.contains(trimmed.left(n).trimmed()))continue;
        if(!original.isEmpty())lines<<line;
    }
    if(!seen){lines.prepend("[Desktop Entry]");main=true;}
    if(main)appendMissing();
    return (lines.join('\n').trimmed()+'\n').toUtf8();
}
QString CommandShortcut::create(const QString &directory,const CommandShortcutData &d,QString *error){
    if(!validate(d,error))return {};
    QString base=d.name.trimmed();for(QChar &c:base)if(c=='/'||c=='\\'||!c.isPrint())c=' ';
    base=base.simplified();while(base.toUtf8().size()>180)base.chop(1);
    if(base.isEmpty()||base=="."||base==".."||base.startsWith(".omd-"))base="Команда";
    const QByteArray contents=encode(d);
    for(int n=1;n<10000;++n){
        const QString path=QDir(directory).filePath(base+(n==1?QString():QString(" (%1)").arg(n))+".desktop");
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)){if(QFileInfo::exists(path)||QFileInfo(path).isSymLink())continue;if(error)*error="Не удалось создать ярлык: "+file.errorString();return {};}
        if(!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)||file.write(contents)!=contents.size()||!file.flush()){
            if(error)*error="Не удалось завершить запись. Файл оставлен для проверки: "+path;return {};
        }
        return path;
    }
    if(error)*error="Слишком много ярлыков с таким названием.";return {};
}
bool CommandShortcut::launch(const CommandShortcutData &d,QString *error){
    if(!validate(d,error))return false;
    const QString cwd=d.directory.isEmpty()?QDir::homePath():d.directory;
    if(!QFileInfo(cwd).isDir()){if(error)*error="Рабочая папка недоступна. Проверьте путь или подключите диск.";return false;}
    const auto shell=shellArguments(d);
    if(!d.terminal)return LauncherUtil::startDetachedWindowedProgram("/bin/sh",shell,cwd);
    QStringList candidates;const QString configured=qEnvironmentVariable("TERMINAL");
    if(!configured.isEmpty()&&!configured.contains(' '))candidates<<configured;
    candidates<<"kitty"<<"konsole"<<"foot"<<"alacritty"<<"wezterm"<<"gnome-terminal"<<"xfce4-terminal"<<"xterm";
    for(const auto &candidate:candidates){
        const QString program=QStandardPaths::findExecutable(candidate);if(program.isEmpty())continue;
        const QString name=QFileInfo(program).fileName();QStringList args;
        if(name=="kitty")args={"--directory",cwd,"--"};
        else if(name=="konsole")args={"--workdir",cwd,"-e"};
        else if(name=="foot")args={"--working-directory="+cwd,"--"};
        else if(name=="alacritty")args={"--working-directory",cwd,"-e"};
        else if(name=="wezterm")args={"start","--cwd",cwd,"--"};
        else if(name=="gnome-terminal")args={"--working-directory="+cwd,"--"};
        else if(name=="xfce4-terminal")args={"--working-directory="+cwd,"--execute"};
        else if(name=="xterm")args={"-e"};else continue;
        args<<"/bin/sh";args.append(shell);
        return LauncherUtil::startDetachedWindowedProgram(program,args,cwd);
    }
    if(error)*error="Терминал не найден. Установите Kitty, Konsole или другой поддерживаемый терминал либо отключите запуск в терминале.";return false;
}
QString CommandShortcut::chooseApplicationIcon(QWidget *parent){
    PropertiesDialog picker(PropertiesDialog::Settings{},parent,true,true);QString selected;
    QObject::connect(&picker,&PropertiesDialog::applicationShortcutRequested,&picker,[&](const QString &path){QFile file(path);if(!file.open(QIODevice::ReadOnly))return;const QString icon=fields(file.read(1024*1024)).value("Icon");selected=icon.isEmpty()?QString("application-x-executable"):icon;picker.accept();});
    picker.exec();return selected;
}
